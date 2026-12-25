package game

import (
	"fujigolf/internal/bot"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
)

// settings: each one's label and choices, as the waiting room shows them.
var settings = [proto.NSettings]struct {
	label   string
	choices []string
}{
	proto.SetHoles:  {"HOLES", []string{"ALL", "FRONT 9", "BACK 9", "THREE"}},
	proto.SetPlay:   {"PLAY", []string{"IN TURN", "ALL AT ONCE"}},
	proto.SetBots:   {"BOTS", []string{"0", "1", "2", "3", "4", "5", "6", "7"}},
	proto.SetSkill:  {"BOT SKILL", nil}, // MIXED, then the tiers (init)
	proto.SetWind:   {"WIND", []string{"CALM", "BREEZY", "WINDY"}},
	proto.SetClock:  {"SHOT CLOCK", []string{"OFF", "30 SEC", "45 SEC", "60 SEC", "90 SEC"}},
	proto.SetGimme:  {"GIMMES", []string{"OFF", "2 FEET", "4 FEET"}},
	proto.SetGreens: {"GREENS", []string{"AS BUILT", "FLAT"}},
}

func init() {
	s := &settings[proto.SetSkill]
	s.choices = []string{"MIXED"}
	for _, t := range bot.Tiers {
		s.choices = append(s.choices, t.Name)
	}
}

// Setting is a setting's label and its choices, as the catalog has them.
func Setting(num int) (label string, choices []string) {
	return settings[num].label, settings[num].choices
}

var lieNames = [proto.NLies]string{"TEE", "FAIRWAY", "ROUGH", "SAND", "GREEN"}

var messages = [proto.NMessages]string{
	proto.MsgNone: "", proto.MsgFairway: "ON THE FAIRWAY", proto.MsgRough: "IN THE ROUGH",
	proto.MsgSand: "IN THE SAND", proto.MsgGreen: "ON THE GREEN", proto.MsgWater: "IN THE WATER",
	proto.MsgOut: "OUT OF BOUNDS", proto.MsgTree: "OFF A TREE", proto.MsgGimme: "GIMME",
	proto.MsgPickUp: "PICKED UP", proto.MsgAce: "HOLE IN ONE", proto.MsgAlbatross: "ALBATROSS",
	proto.MsgEagle: "EAGLE", proto.MsgBirdie: "BIRDIE", proto.MsgPar: "PAR", proto.MsgBogey: "BOGEY",
	proto.MsgDouble: "DOUBLE BOGEY", proto.MsgHoled: "IN THE HOLE", proto.MsgClock: "OUT OF TIME",
}

// Catalog is the CATALOG document: the words and numbers every client
// shows, so they are the server's to change.
//
//	version
//	clubs:    n, then carry16 and a name each
//	lies:     n names
//	tiers:    n names
//	settings: n, then a label, a count and that many choices each
//	messages: n names
//
// A name is its length, then its letters.
func Catalog() []byte {
	b := []byte{proto.Version}
	str := func(s string) { b = append(append(b, byte(len(s))), s...) }
	b = append(b, byte(len(sim.Clubs)))
	for _, c := range sim.Clubs {
		b = append(b, byte(int(c.Carry)), byte(int(c.Carry)>>8))
		str(c.Name)
	}
	b = append(b, byte(len(lieNames)))
	for _, n := range lieNames {
		str(n)
	}
	b = append(b, byte(len(bot.Tiers)))
	for _, t := range bot.Tiers {
		str(t.Name)
	}
	b = append(b, proto.NSettings)
	for _, s := range settings {
		str(s.label)
		b = append(b, byte(len(s.choices)))
		for _, c := range s.choices {
			str(c)
		}
	}
	b = append(b, proto.NMessages)
	for _, m := range messages {
		str(m)
	}
	return b
}
