package proto

import (
	"fmt"
	"io"
)

// CHeader writes the wire constants as C #defines: src/proto.h, which the
// assembly includes are made from too (make proto).
func CHeader(w io.Writer) {
	fmt.Fprintln(w, "/* FujiNet Golf wire constants. Made by `make proto` from")
	fmt.Fprintln(w, "   server/internal/proto: do not edit. See docs/PROTOCOL.md. */")
	fmt.Fprintln(w, "#ifndef PROTO_H\n#define PROTO_H")
	group := func(title string, kv ...any) {
		fmt.Fprintf(w, "\n/* %s */\n", title)
		for i := 0; i < len(kv); i += 2 {
			fmt.Fprintf(w, "#define %-18s %d\n", kv[i], kv[i+1])
		}
	}
	group("sizes",
		"PROTO_VERSION", Version, "MAX_FRAME", MaxFrame, "MAX_PAYLOAD", MaxPayload, "WINDOW", Window,
		"GOLF_PORT", Port, "GOLF_APPKEY", AppKey, "NAME_LEN", NameLen, "ROOM_LEN", RoomLen, "SEATS", Seats,
		"NO_SEAT", NoSeat, "MAX_HOLES", MaxHoles, "ROOM_REC", RoomRec, "HELLO_LEN", HelloLen,
		"HELLO_LEN_PAL", HelloLenPal, "HELLO_LEN_TXT", HelloLenTxt, "TEXT_MIN", TextMin, "TEXT_MAX", TextMax,
		"COURSE_NAME", CourseName, "AUTHOR_LEN", AuthorLen, "COURSE_REC", CourseRec)
	group("HELLO",
		"H_FLAGS", HFlags, "H_ROOM", HRoom, "H_NAME", HName, "H_W", HW, "H_H", HH, "H_PAR", HPar, "H_HZ", HHz,
		"H_FAMILY", HFamily, "H_P1", HP1, "H_P2", HP2, "H_P3", HP3, "H_FG", HFg, "H_BUF", HBuf, "H_CAPS", HCaps,
		"H_PLAT", HPlat, "H_FG2", HFg2, "H_TEXT", HText, "HELLO_WATCH", HelloWatch)
	group("display families", "FAM_FREE", FamFree, "FAM_LINE", FamLine, "FAM_CELL", FamCell, "FAM_CARD", FamCard,
		"FAM_PAL", FamPal, "FAM_SPLIT", FamSplit, "FAM_VDC", FamVdc, "FAM_TILE", FamTile)
	group("a split family's inks", "SPLIT_WHITE", InkWhite, "SPLIT_FLAG", InkFlag, "SPLIT_GOLFER", InkGolfer,
		"SPLIT_NONE", InkNone, "SPLIT_INKS", NInks, "SPLIT_MASK", InkMask, "SPLIT_TARGET", SplitTarget,
		"SPLIT_MARGIN", SplitMargin, "SPLIT_GRID", SplitGrid)
	group("an 8244 scene's bands", "VDC_LOAD", VdcLoad)
	group("capabilities", "CAP_EXACT", CapExact, "CAP_PLAIN", CapPlain, "CAP_EDGE", CapEdge)
	group("platforms", "PLAT_TEST", PlatTest, "PLAT_ATARI", PlatAtari, "PLAT_ATARI5200", PlatAtari5200,
		"PLAT_ADAM", PlatAdam, "PLAT_COLECO", PlatColeco, "PLAT_APPLE2", PlatApple2,
		"PLAT_COCO", PlatCoco, "PLAT_COCO3", PlatCoco3,
		"PLAT_MSDOS", PlatMsdos, "PLAT_MSDOS_JR", PlatMsdosJr, "PLAT_MSDOS_VGA", PlatMsdosVga,
		"PLAT_INTV", PlatIntv, "PLAT_H89", PlatH89, "PLAT_ATARI2600", PlatAtari2600, "PLAT_ASTROCADE", PlatAstrocade, "PLAT_CHANNELF", PlatChannelF,
		"PLAT_STUDIO2", PlatStudio2, "PLAT_OSIC1P", PlatOsic1p, "PLAT_ZXSPECTRUM", PlatZXSpectrum, "PLAT_ODYSSEY2", PlatOdyssey2, "PLAT_ARCADIA", PlatArcadia, "PLAT_NES", PlatNes, "PLAT_SMS", PlatSms, "PLAT_ATARI7800", PlatAtari7800, "PLAT_APPLE2GS", PlatApple2gs, "PLAT_PMD85", PlatPmd85)
	group("classes",
		"C_SKY", CSky, "C_ROUGH", CRough, "C_FAIRWAY", CFairway, "C_GREEN", CGreen, "C_SAND", CSand,
		"C_WATER", CWater, "C_LEAF", CLeaf, "C_DARK", CDark, "C_TRUNK", CTrunk, "C_CUP", CCup, "N_CLASSES", NClasses)
	group("scene kinds", "SK_VIEW", SkView, "SK_PUTT", SkPutt, "SK_MAP", SkMap)
	group("SCENE header",
		"SN_SV", SnSV, "SN_KIND", SnKind, "SN_HORIZON", SnHorizon, "SN_BALLX", SnBallX, "SN_BALLY", SnBallY,
		"SN_PINX", SnPinX, "SN_PINY", SnPinY, "SN_PINH", SnPinH, "SN_AIMROW", SnAimRow, "SN_AIMX", SnAimX,
		"SN_AIMLO", SnAimLo, "SN_AIMHI", SnAimHi, "SCENE_HDR", SceneHdr, "ROW_REPEAT", RowRepeat,
		"NO_HORIZON", NoHorizon, "NO_BALL", NoBall, "AIM_QUARTER", AimQuarter, "V_LAST", VLast)
	group("SCRIPT ops",
		"OP_END", OpEnd, "OP_SET", OpSet, "OP_FLY", OpFly, "OP_SIZE", OpSize, "OP_SOUND", OpSound, "OP_WAIT", OpWait,
		"OP_SWING", OpSwing, "SIZE_NO_SHADOW", SizeNoShadow, "S_LAST_FRAME", SLastFrame, "S_LAST_SEG", SLastSeg)
	group("sounds",
		"SND_HIT", SndHit, "SND_PUTT", SndPutt, "SND_BOUNCE", SndBounce, "SND_SAND", SndSand, "SND_SPLASH", SndSplash,
		"SND_TREE", SndTree, "SND_CUP", SndCup, "SND_ROLL", SndRoll)
	group("client -> server",
		"SC_HELLO", SCHello, "SC_ROOMS", SCRooms, "SC_ACT", SCAct, "SC_DONE", SCDone, "SC_RESYNC", SCResync,
		"SC_CREDIT", SCCredit, "SC_PING", SCPing, "SC_BYE", SCBye, "SC_COURSES", SCCourses, "CREDIT_QUIET", CreditQuiet,
		"RESYNC_STATE", ResyncState)
	group("server -> client",
		"CS_PATCH", CSPatch, "CS_COMMIT", CSCommit, "CS_ROOM", CSRoom, "CS_ERROR", CSError, "CS_CATALOG", CSCatalog,
		"CS_SCENE", CSScene, "CS_SCRIPT", CSScript, "CS_COURSE", CSCourse, "CS_TEXT", CSText)
	group("rows of words", "TEXT_TALK", TextTalk, "TEXT_WATCH", TextWatch, "N_TEXTS", NTexts)
	group("errors", "ERR_NO_ROOM", ErrNoRoom, "ERR_VERSION", ErrVersion, "ERR_FULL", ErrFull, "ERR_CAPS", ErrCaps)
	group("actions",
		"ACT_AIM", ActAim, "ACT_CLUB", ActClub, "ACT_TURN", ActTurn, "ACT_SWING", ActSwing, "ACT_VIEW", ActView,
		"ACT_SET", ActSet, "ACT_COURSE", ActCourse, "ACT_START", ActStart, "ACT_DONE", ActDone, "ACT_LEAVE", ActLeave,
		"ACT_SIT", ActSit)
	group("phases", "PH_WAIT", PhWait, "PH_PLAY", PhPlay, "PH_CARD", PhCard, "PH_OVER", PhOver)
	group("what a seat is doing", "SS_WAIT", SsWait, "SS_AIM", SsAim, "SS_FLY", SsFly, "SS_IN", SsIn)
	group("seat flags", "SF_USED", SfUsed, "SF_HUMAN", SfHuman, "SF_CONN", SfConn, "SF_AWAY", SfAway, "SF_IN", SfIn)
	group("lies", "LIE_TEE", LieTee, "LIE_FAIRWAY", LieFairway, "LIE_ROUGH", LieRough, "LIE_SAND", LieSand,
		"LIE_GREEN", LieGreen, "N_LIES", NLies)
	group("settings",
		"SET_HOLES", SetHoles, "SET_PLAY", SetPlay, "SET_BOTS", SetBots, "SET_SKILL", SetSkill, "SET_WIND", SetWind,
		"SET_CLOCK", SetClock, "SET_GIMME", SetGimme, "SET_GREENS", SetGreens, "N_SETTINGS", NSettings,
		"PLAY_TURNS", PlayTurns, "PLAY_TOGETHER", PlayTogether)
	group("messages",
		"MSG_NONE", MsgNone, "MSG_FAIRWAY", MsgFairway, "MSG_ROUGH", MsgRough, "MSG_SAND", MsgSand, "MSG_GREEN", MsgGreen,
		"MSG_WATER", MsgWater, "MSG_OUT", MsgOut, "MSG_TREE", MsgTree, "MSG_GIMME", MsgGimme, "MSG_PICKUP", MsgPickUp,
		"MSG_ACE", MsgAce, "MSG_ALBATROSS", MsgAlbatross, "MSG_EAGLE", MsgEagle, "MSG_BIRDIE", MsgBirdie, "MSG_PAR", MsgPar,
		"MSG_BOGEY", MsgBogey, "MSG_DOUBLE", MsgDouble, "MSG_HOLED", MsgHoled, "MSG_CLOCK", MsgClock, "N_MESSAGES", NMessages)
	group("STATE",
		"O_PHASE", OPhase, "O_SEAT", OSeat, "O_HOST", OHost, "O_HOLE", OHole, "O_ROUND_AT", ORoundAt, "O_ROUND_OF", ORoundOf,
		"O_PAR", OPar, "O_YARDS", OYards, "O_SUBJECT", OSubject, "O_SUB", OSub, "O_TURN", OTurn, "O_SV", OSV, "O_SID", OSID,
		"O_LIE", OLie, "O_DIST", ODist, "O_UNIT", OUnit, "O_CLUB", OClub, "O_STROKE", OStroke, "O_WIND_DIR", OWindDir,
		"O_WIND_MPH", OWindMph, "O_AIMX", OAimX, "O_PUTT_FT", OPuttFt, "O_FALL_DIR", OFallDir, "O_FALL_PCT", OFallPct,
		"O_CLOCK", OClock, "O_MSG", OMsg, "O_MSG_SEAT", OMsgSeat, "O_MSG_VAL", OMsgVal, "O_MSG_N", OMsgN, "O_SET", OSet,
		"O_COURSE", OCourse, "O_CNAME", OCName, "O_CAUTHOR", OCAuthor, "O_CPAR", OCPar, "O_CHOLES", OCHoles,
		"O_CAT_LEN", OCatLen, "O_CAT_SUM", OCatSum, "O_SEATS", OSeats, "SEAT_REC", SeatRec,
		"S_NAME", SName, "S_FLAGS", SFlags, "S_STROKES", SStrokes, "S_TO_PAR", SToPar, "S_THRU", SThru, "S_SUB", SSub,
		"S_MAPX", SMapX, "S_MAPY", SMapY, "O_CARD_PAR", OCardPar, "O_CARD", OCard, "STATE_LEN", StateLen)
	fmt.Fprintln(w, "\n#endif")
}
