// golfd is FujiNet Golf's server: the rooms on a stream port, and (with
// -web) the course editor and the course library over HTTP.
//
//	golfd                         rooms on :9914, built-in courses only
//	golfd -data ./data -web :9915 ...and the editor, courses kept in ./data
//	golfd -library http://host:9915/   rooms only, courses pulled from a library elsewhere
package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"os/signal"
	"strconv"
	"strings"
	"syscall"
	"time"

	"fujigolf/internal/game"
	"fujigolf/internal/library"
	"fujigolf/internal/lobby"
	"fujigolf/internal/proto"
	"fujigolf/internal/server"
	"fujigolf/internal/web"
)

func env(k, def string) string {
	if v := os.Getenv(k); v != "" {
		return v
	}
	return def
}

// platforms the lobby can list a client image for (GOLF_CLIENT_<NAME>)
var platforms = []struct{ env, lobby string }{
	{"ATARI", "atari"}, {"ATARI5200", "atari5200"}, {"ADAM", "adam"}, {"COLECO", "coleco"},
	{"APPLE2", "apple2"},
	{"COCO", "coco"},
	{"MSDOS", "msdos"},
	{"INTV", "intv"},
	{"H89", "h89"},
	{"ATARI2600", "atari2600"},
	{"ASTROCADE", "astrocade"},
	{"CHANNELF", "channelf"},
	{"STUDIO2", "studio2"},
	{"OSIC1P", "osic1p"},
	{"ZXSPECTRUM", "spectrum"}, {"NES", "nes"}, {"SMS", "sms"}, {"ATARI7800", "atari7800"},
	{"ARCADIA", "arcadia"},
	{"O2", "o2"},
	{"PMD85", "pmd85"},
}

func main() {
	addr := flag.String("stream", env("GOLF_STREAM_ADDR", fmt.Sprintf(":%d", proto.Port)), "stream listen address (\"\": no rooms)")
	webAddr := flag.String("web", os.Getenv("GOLF_WEB_ADDR"), "serve the editor and the course library here (\"\": don't)")
	data := flag.String("data", os.Getenv("GOLF_DATA"), "folder the courses made in the editor are kept in (\"\": memory only)")
	follow := flag.String("library", os.Getenv("GOLF_LIBRARY"), "pull published courses from a golfd -web at this URL")
	seed := flag.Uint64("seed", uint64(time.Now().UnixNano()), "the rooms' luck")
	cheader := flag.Bool("cheader", false, "write src/proto.h to stdout and exit")
	catalog := flag.String("catalog", "", "write the CATALOG's bytes to this file and exit (a client keeping it in ROM)")
	hide := flag.Int("hide", 0, "take course NUM off the list (in -data) and exit")
	devset := flag.String("devset", os.Getenv("GOLF_DEVSET"), "dev rooms' settings: holes=3,play=1,bots=2,skill=0,wind=0,clock=0,gimme=0,greens=0 (each a choice's index)")
	flag.Parse()
	if *cheader {
		proto.CHeader(os.Stdout)
		return
	}
	if *catalog != "" {
		if err := os.WriteFile(*catalog, game.Catalog(), 0o644); err != nil {
			log.Fatal(err)
		}
		return
	}
	if err := parseDevset(*devset); err != nil {
		log.Fatal(err)
	}
	lib, err := library.Open(*data)
	if err != nil {
		log.Fatal(err)
	}
	if *hide != 0 {
		if err := lib.Hide(*hide); err != nil {
			log.Fatal(err)
		}
		log.Printf("course %d is off the list", *hide)
		return
	}
	log.Printf("library: %d courses", len(lib.List()))
	stop := make(chan struct{})
	done := make(chan struct{})
	if *follow != "" {
		go lib.Follow(*follow, time.Minute, stop, log.Printf)
	}
	if *webAddr != "" {
		web.TrustProxy = os.Getenv("GOLF_WEB_PROXY") != "" // behind a proxy that sets X-Forwarded-For
		if _, err := web.Listen(*webAddr, lib); err != nil {
			log.Fatal(err)
		}
	}
	if *addr == "" {
		close(done)
	} else {
		s := server.New(*seed, lib)
		if lb := os.Getenv("GOLF_LOBBY"); lb != "" {
			ep := map[string]string{"qa": lobby.QA, "prod": lobby.Prod}[lb]
			if ep == "" {
				ep = lb
			}
			cfg := lobby.Config{Endpoint: ep, Game: "FujiNet Golf", AppKey: proto.AppKey,
				Region: env("GOLF_REGION", "us"), ServerURL: env("GOLF_SERVER_URL", fmt.Sprintf("tcp://localhost:%d/", proto.Port))}
			for _, p := range platforms {
				if u := os.Getenv("GOLF_CLIENT_" + p.env); u != "" {
					cfg.Clients = append(cfg.Clients, lobby.Client{Platform: p.lobby, URL: u})
				}
			}
			pub := lobby.New(cfg)
			s.OnChange = func(ri server.RoomInfo) { pub.Notify(lobby.Table{ID: ri.ID, Name: ri.Name, Players: ri.Humans}) }
			var ts []lobby.Table
			for _, ri := range s.Rooms(false) {
				ts = append(ts, lobby.Table{ID: ri.ID, Name: ri.Name, Players: ri.Humans})
			}
			log.Printf("lobby: %s", cfg)
			go func() { pub.Run(ts, stop); close(done) }()
		} else {
			close(done)
		}
		if _, err := s.Listen(*addr); err != nil {
			log.Fatal(err)
		}
		log.Printf("rooms: %s", strings.Join(func() (n []string) {
			for _, r := range s.Rooms(false) {
				n = append(n, r.ID+" "+r.Name)
			}
			return
		}(), ", "))
		go s.Run(time.Second/game.Hz/2, stop)
	}

	sig := make(chan os.Signal, 1)
	signal.Notify(sig, os.Interrupt, syscall.SIGTERM)
	<-sig
	close(stop)
	select {
	case <-done:
	case <-time.After(15 * time.Second):
	}
}

// parseDevset fills server.DevSettings from "name=value,...": each value is
// the index of the setting's choice.
func parseDevset(s string) error {
	if s == "" {
		return nil
	}
	keys := map[string]int{"holes": proto.SetHoles, "play": proto.SetPlay, "bots": proto.SetBots, "skill": proto.SetSkill,
		"wind": proto.SetWind, "clock": proto.SetClock, "gimme": proto.SetGimme, "greens": proto.SetGreens}
	for _, kv := range strings.Split(s, ",") {
		k, v, ok := strings.Cut(kv, "=")
		key, known := keys[k]
		n, err := strconv.Atoi(v)
		if !ok || !known || err != nil || n < 0 {
			return fmt.Errorf("devset: %q", kv)
		}
		server.DevSettings[key] = n
	}
	return nil
}
