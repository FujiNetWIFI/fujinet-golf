// vcstap stands between an Atari 2600 client's FujiNet and golfd in the
// live rig (tools/a26rig): every byte passes as it came, and the documents
// the server sends are also written out as they become whole, so the rig
// can hold the console's memory and its picture to them (cmd/vcscheck).
//
//	vcstap -listen 127.0.0.1:9916 -server 127.0.0.1:9914 -out DIR
//
// DIR/scene-N.bin is scene number N's bytes (the newest with that number;
// one it replaces is kept as scene-N.was-C.bin),
// DIR/state.bin the STATE as last committed and DIR/state-00042.bin as the
// 42nd commit left it, DIR/script-S-G.bin shot S's segment G,
// DIR/catalog.bin the CATALOG. DIR/tap.log says what passed.
package main

import (
	"bytes"
	"flag"
	"fmt"
	"io"
	"log"
	"net"
	"os"
	"path/filepath"
	"sync/atomic"

	"fujigolf/internal/proto"
)

// stream is one connection's bytes from the server, taken apart as a
// client takes them (internal/client's Step and apply).
type stream struct {
	out     string
	frame   []byte // the frame arriving, still stuffed
	stage   [proto.StateLen]byte
	scene   []byte
	num     byte
	seg     []byte
	segID   [2]byte
	catalog []byte
	bytes   int
}

var commits atomic.Int64

// keep writes a document whole or not at all (the rig reads it meanwhile).
func (str *stream) keep(name string, data []byte) {
	path := filepath.Join(str.out, name)
	if err := os.WriteFile(path+".new", data, 0o644); err != nil {
		log.Fatal(err)
	}
	if err := os.Rename(path+".new", path); err != nil {
		log.Fatal(err)
	}
}

func (str *stream) feed(data []byte) {
	for _, one := range data {
		str.bytes++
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
		if !good {
			continue
		}
		switch typ {
		case proto.CSPatch:
			proto.ApplyPatch(str.stage[:], body)
		case proto.CSCommit:
			commits.Add(1) // (every connection's: a client that dials again goes on in the same folder)
			str.keep("state.bin", str.stage[:])
			str.keep(fmt.Sprintf("state-%05d.bin", commits.Load()), str.stage[:])
			log.Printf("commit at byte %d (taken %d): phase %d subject %d sub %d sv %d", str.bytes, str.bytes&255,
				str.stage[proto.OPhase], str.stage[proto.OSubject], str.stage[proto.OSub], str.stage[proto.OSV])
		case proto.CSCatalog:
			if len(body) >= 2 {
				if off := int(body[0]) | int(body[1])<<8; off <= len(str.catalog) {
					str.catalog = append(str.catalog[:off], body[2:]...)
					str.keep("catalog.bin", str.catalog)
				}
			}
		case proto.CSText:
			if len(body) >= 1 && body[0] == 0 {
				talks++
				str.keep(fmt.Sprintf("talk-%03d.txt", talks), body[1:])
			}
		case proto.CSScene:
			if len(body) < 4 {
				continue
			}
			num, flags, off := body[0], body[1], int(body[2])|int(body[3])<<8
			if off == 0 { // a new scene: whatever was arriving is dropped
				str.num, str.scene = num, str.scene[:0]
			}
			if num != str.num || off != len(str.scene) {
				continue
			}
			str.scene = append(str.scene, body[4:]...)
			if flags&proto.VLast != 0 {
				// a client that dials again is sent its scenes from 1: the one
				// a number had before is kept beside the new one
				name := fmt.Sprintf("scene-%d.bin", num)
				if was, err := os.ReadFile(filepath.Join(str.out, name)); err == nil && !bytes.Equal(was, str.scene) {
					str.keep(fmt.Sprintf("scene-%d.was-%d.bin", num, commits.Load()), was)
				}
				str.keep(name, str.scene)
				log.Printf("scene %d whole at byte %d: kind %d, %d bytes", num, str.bytes, str.scene[proto.SnKind], len(str.scene))
			}
		case proto.CSScript:
			if len(body) < 5 {
				continue
			}
			off := int(body[3]) | int(body[4])<<8
			if off == 0 {
				str.seg, str.segID = str.seg[:0], [2]byte{body[0], body[1]}
			}
			if str.segID != [2]byte{body[0], body[1]} || off != len(str.seg) {
				continue
			}
			str.seg = append(str.seg, body[5:]...)
			if body[2]&proto.SLastFrame != 0 {
				str.keep(fmt.Sprintf("script-%d-%d.bin", body[0], body[1]), str.seg)
				log.Printf("script %d segment %d whole at byte %d: %d bytes, flags %d", body[0], body[1], str.bytes, len(str.seg), body[2])
			}
		}
	}
}

func serve(client net.Conn, server, out string) {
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
	str := &stream{out: out}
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

var talks int

func main() {
	listen := flag.String("listen", "127.0.0.1:9916", "where the client's FujiNet connects")
	server := flag.String("server", "127.0.0.1:9914", "golfd's stream port (or a proxy in front of it)")
	out := flag.String("out", ".", "the folder for the documents")
	flag.Parse()
	if err := os.MkdirAll(*out, 0o755); err != nil {
		log.Fatal(err)
	}
	logFile, err := os.Create(filepath.Join(*out, "tap.log"))
	if err != nil {
		log.Fatal(err)
	}
	log.SetOutput(logFile)
	door, err := net.Listen("tcp", *listen)
	if err != nil {
		log.Fatal(err)
	}
	for {
		client, err := door.Accept()
		if err != nil {
			log.Fatal(err)
		}
		go serve(client, *server, *out)
	}
}
