// golfbot is a player for the rigs: it takes a seat in a room, starts the
// round if it is the host, plays its shots with the caddie's club along the
// caddie's line (internal/client's Auto) and passes the scorecards, till
// the round is over. A client under test can then join a room where a game
// is going on, or play against someone who is not a bot of the server's.
//
//	golfbot host:port ROOM NAME [-wait SECONDS] [-slow MILLISECONDS]
//
// -wait: how long it sits in the waiting room before it starts the round
// (default 0); -slow: a pause before each of its swings (default 2000: a
// client that joins late sees it happen).
package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"time"

	"fujigolf/internal/client"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

func main() {
	wait := flag.Float64("wait", 0, "seconds in the waiting room before the start")
	slow := flag.Int("slow", 2000, "milliseconds before each swing")
	flag.Usage = func() {
		fmt.Fprintln(os.Stderr, "usage: golfbot [-wait S] [-slow MS] host:port ROOM NAME")
	}
	flag.Parse()
	if flag.NArg() != 3 {
		flag.Usage()
		os.Exit(2)
	}
	c, err := client.Dial(flag.Arg(0))
	if err != nil {
		log.Fatal(err)
	}
	defer c.Close()
	if err := c.Hello(flag.Arg(1), flag.Arg(2), project.Presets["atari"], false); err != nil {
		log.Fatal(err)
	}
	if err := c.Until(8*time.Second, func() bool { return c.Commits > 0 && len(c.Catalog) == c.Get16(proto.OCatLen) }); err != nil {
		log.Fatalf("no state: %v", err)
	}
	log.Printf("%s in seat %d of %s", flag.Arg(2), c.Seat(), flag.Arg(1))
	c.Until(time.Duration(*wait*float64(time.Second)), func() bool { return c.Phase() != proto.PhWait })
	if c.Phase() == proto.PhWait {
		if _, err := c.Act(proto.ActStart); err != nil {
			log.Fatal(err)
		}
	}
	played := false
	for !(played && c.Phase() == proto.PhOver) {
		if _, err := c.Step(20 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
			log.Fatal(err)
		}
		switch c.Phase() {
		case proto.PhPlay:
			played = true
			if c.Subject() == c.Seat() && c.Sub() == proto.SsAim && *slow > 0 {
				c.Until(time.Duration(*slow)*time.Millisecond, func() bool { return c.Subject() != c.Seat() })
			}
			if did, err := c.Auto(); err != nil {
				log.Fatal(err)
			} else if did == "swing" {
				log.Printf("hole %d: a swing", c.State[proto.OHole])
			}
		case proto.PhCard:
			c.Act(proto.ActDone)
		}
	}
	log.Print("the round is over")
	c.Bye()
}
