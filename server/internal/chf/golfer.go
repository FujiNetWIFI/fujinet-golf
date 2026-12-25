package chf

// The golfer is seen from behind the ball: he stands to its left and faces
// right, the club's head a pixel short of it. h is his cap, his shoes and
// the club's grip, f his face and hands, s his shirt, t his trousers, k the
// club. Original art.
const (
	GolferW     = 16
	GolferRows  = 15
	GolferPoses = 5
)

var golferArt = [GolferPoses][GolferRows]string{
	{ // 0 address: the club behind the ball
		"......hhhh......",
		".....hhhhhh.....",
		"......fff.......",
		".....ssss.......",
		"....ssssss......",
		"....sssssss.....",
		"....ssss.sff....",
		"....ssss..ff....",
		"....ssss...k....",
		"....tttt...k....",
		"....ttttt...k...",
		"....tt.tt...k...",
		"....tt.tt....k..",
		"....tt.tt....k..",
		"....hhhhhh...kk.",
	},
	{ // 1 half way back
		"......hhhh......",
		".....hhhhhh.....",
		"......fff.......",
		"k....ssss.......",
		".kk.ssssss......",
		"...ffssssss.....",
		"...ffssssss.....",
		"....ssssss......",
		"....ssss........",
		"....tttt........",
		"....ttttt.......",
		"....tt.tt.......",
		"....tt.ttt......",
		"....tt..tt......",
		"....hhh.hhh.....",
	},
	{ // 2 the top of the swing
		"......hhhh...k..",
		"..ff.hhhhhh.k...",
		"..ffkkfffkkk....",
		"...sssssss......",
		"....ssssss......",
		"....ssssss......",
		"....sssss.......",
		"....ssss........",
		"....ssss........",
		"....tttt........",
		"....ttttt.......",
		"....tt.tt.......",
		"....tt.ttt......",
		"....tt..tt......",
		"....hhh.hhh.....",
	},
	{ // 3 through the ball
		"......hhhh......",
		".....hhhhhh.....",
		"......fff.......",
		".....ssss.......",
		"....ssssss......",
		"....sssssss.....",
		"....ssss.sff....",
		"....ssss..ffkk..",
		"....ssss.....kkk",
		"....tttt........",
		"....ttttt.......",
		"...ttt.tt.......",
		"...tt..tt.......",
		"...tt..tt.......",
		"...hhh.hhh......",
	},
	{ // 4 the finish
		"......hhhh......",
		"..k..hhhhhh.....",
		"...k..fffff.....",
		"....kssssff.....",
		"....ksssss......",
		"....ssssss......",
		"....sssss.......",
		"....ssss........",
		"....ssss........",
		".....tttt.......",
		".....tttt.......",
		".....tt.tt......",
		"....tt..tt......",
		"....tt..tt......",
		"...hhh..hhh.....",
	},
}

// GolferPose is a pose's rows, for the client's tables.
func GolferPose(pose int) [GolferRows]string { return golferArt[pose] }
