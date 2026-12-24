// intvtap stands between an Intellivision client's FujiNet and golfd in
// the live rig (tools/intvrig): every byte passes as it came, and each
// whole scene the server sends is also written out as the display the
// console should then hold (as refview's fixture writes them), so the rig
// can hold the machine's own picture memory to it after every scene of a
// round.
//
//	intvtap -listen 127.0.0.1:9916 -server 127.0.0.1:9914 -out DIR
//
// DIR/scene-N.stic is scene number N's, the newest with that number.
package main

import (
	"flag"
	"fmt"
	"io"
	"log"
	"net"
	"os"
	"path/filepath"

	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// stream is one connection's bytes from the server, taken apart as a
// client takes them (internal/client's Step and apply, for scenes alone).
type stream struct {
	caps  project.Caps
	out   string
	frame []byte // the frame arriving, still stuffed
	scene []byte // the scene arriving
	num   byte   // its number
	whole int    // scenes whole so far
}

func (str *stream) feed(data []byte) {
	for _, one := range data {
		if one != 0 {
			str.frame = append(str.frame, one)
			continue
		}
		raw, good := proto.COBSDecode(str.frame)
		str.frame = str.frame[:0]
		if !good {
			continue
		}
		typ, body, good := proto.Unframe(raw)
		if !good || typ != proto.CSScene || len(body) < 4 {
			continue
		}
		num, flags, off := body[0], body[1], int(body[2])|int(body[3])<<8
		if off == 0 { // a new scene: whatever was arriving is dropped
			str.num, str.scene = num, str.scene[:0]
		}
		if num != str.num || off != len(str.scene) {
			continue // a piece was lost: the next scene
		}
		str.scene = append(str.scene, body[4:]...)
		if flags&proto.VLast != 0 {
			str.write()
			str.scene = str.scene[:0]
			str.num = num + 1 // (no piece of this one again)
		}
	}
}

// write: the whole scene as the console's display, under its number.
func (str *stream) write() {
	scene, err := view.Decode(str.scene, str.caps)
	if err != nil {
		log.Printf("scene %d: %v", str.num, err)
		return
	}
	scr, err := look.IntvScreen(scene)
	if err != nil {
		log.Printf("scene %d: %v", str.num, err)
		return
	}
	str.whole++
	name := filepath.Join(str.out, fmt.Sprintf("scene-%d.stic", str.num))
	if err := os.WriteFile(name+".new", []byte(scr.Dump(scene.Cards)), 0o644); err != nil {
		log.Fatal(err)
	}
	if err := os.Rename(name+".new", name); err != nil { // (the rig reads it whole or not at all)
		log.Fatal(err)
	}
	log.Printf("scene %d: kind %d, %d bytes, %d cards (%d scenes)", str.num, scene.Kind, len(str.scene), scene.Cards, str.whole)
}

func serve(client net.Conn, server string, caps project.Caps, out string) {
	defer client.Close()
	upstream, err := net.Dial("tcp", server)
	if err != nil {
		log.Print(err)
		return
	}
	defer upstream.Close()
	go func() {
		io.Copy(upstream, client)
		upstream.Close()
	}()
	str := &stream{caps: caps, out: out}
	buf := make([]byte, 4096)
	for {
		got, err := upstream.Read(buf)
		if got > 0 {
			if _, err := client.Write(buf[:got]); err != nil {
				return
			}
			str.feed(buf[:got])
		}
		if err != nil {
			return
		}
	}
}

func main() {
	listen := flag.String("listen", "127.0.0.1:9916", "where the client's FujiNet connects")
	server := flag.String("server", "127.0.0.1:9914", "golfd's stream port (or a proxy in front of it)")
	out := flag.String("out", ".", "the folder for the scenes")
	as := flag.String("as", "intv", "the client's preset")
	flag.Parse()
	caps, found := project.Presets[*as]
	if !found {
		log.Fatalf("no preset %q", *as)
	}
	if err := os.MkdirAll(*out, 0o755); err != nil {
		log.Fatal(err)
	}
	door, err := net.Listen("tcp", *listen)
	if err != nil {
		log.Fatal(err)
	}
	for {
		client, err := door.Accept()
		if err != nil {
			log.Fatal(err)
		}
		go serve(client, *server, caps, *out)
	}
}
