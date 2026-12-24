// golfping asks a golfd for its rooms and its courses and prints them: is
// the server up, and what is on it. It takes no seat. Exit status 0 when
// both lists came back.
//
//	golfping fujinet.online:9914
package main

import (
	"fmt"
	"os"
	"strings"
	"time"

	"fujigolf/internal/client"
	"fujigolf/internal/proto"
)

func text(b []byte) string { return strings.TrimRight(string(b), "\x00 ") }

func main() {
	if len(os.Args) != 2 {
		fmt.Fprintln(os.Stderr, "usage: golfping host:port")
		os.Exit(2)
	}
	c, err := client.Dial(os.Args[1])
	if err != nil {
		fmt.Fprintln(os.Stderr, "golfping:", err)
		os.Exit(1)
	}
	defer c.Close()
	began := time.Now()
	c.ListRooms(false)
	if err := c.Until(8*time.Second, func() bool { return len(c.Rooms) > 0 }); err != nil {
		fmt.Fprintln(os.Stderr, "golfping: no room list:", err)
		os.Exit(1)
	}
	took := time.Since(began)
	c.Until(300*time.Millisecond, func() bool { return false }) // (the rest of the list)
	fmt.Printf("%s answered in %d ms\n", os.Args[1], took.Milliseconds())
	phases := map[byte]string{proto.PhWait: "waiting", proto.PhPlay: "playing", proto.PhCard: "playing", proto.PhOver: "finishing"}
	for _, r := range c.Rooms {
		fmt.Printf("  room %-8s %-12s %d of %d  %s\n", text(r[0:8]), text(r[8:20]), r[20], r[21], phases[r[22]])
	}
	c.ListCourses(0)
	if err := c.Until(8*time.Second, func() bool { return c.NCourses > 0 && len(c.Courses) > 0 }); err != nil {
		fmt.Fprintln(os.Stderr, "golfping: no course list:", err)
		os.Exit(1)
	}
	c.Until(300*time.Millisecond, func() bool { return false })
	for _, r := range c.Courses {
		fmt.Printf("  course %-4d %-16s by %-8s %d holes, par %d\n", int(r[0])|int(r[1])<<8, text(r[2:2+proto.CourseName]),
			text(r[2+proto.CourseName:2+proto.CourseName+proto.AuthorLen]), r[proto.CourseRec-2], r[proto.CourseRec-1])
	}
	if len(c.Courses) < c.NCourses {
		fmt.Printf("  ...%d courses in all\n", c.NCourses)
	}
	c.Bye()
}
