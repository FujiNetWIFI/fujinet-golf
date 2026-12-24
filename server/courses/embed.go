// Package courses holds the courses every server starts with. They are
// drafts from tools/mkcourse.py's tables (they open in the editor like any
// other course); the layouts and the names are our own.
package courses

import "embed"

// FS is the built-in courses: one JSON file each.
//
//go:embed *.json
var FS embed.FS

// Order is the built-in courses by number: Order[0] is course 1.
var Order = []string{"sio-springs.json", "cartridge-creek.json"}
