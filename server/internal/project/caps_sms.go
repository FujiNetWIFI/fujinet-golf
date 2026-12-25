package project

import "fujigolf/internal/proto"

// The Master System's shape: its client's own (src/sms). The picture is 32
// by 17 tiles of sixteen colours, so any pixel can be any class; the
// client shares its tiles among the cells that are alike.
func init() {
	Presets["sms"] = Caps{W: 256, H: 136, Par: 73, Hz: 60, Family: proto.FamFree, Buf: 512,
		Flags: proto.CapExact, Plat: proto.PlatSms}
}
