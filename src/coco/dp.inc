*
* dp.inc -- the CoCo's direct page ($0E00-$0EFF): what the assembly keeps
* there, by offset. A C entry sets DP to DPAGE and puts 0 back (the Disk
* ROM's code, which the link calls, wants its own); an interrupt sets it
* for itself. The page's top ($EF0 up) is src/coco/fixed.asm's.
*
DPAGE   equ     $0E
DPBASE  equ     $0E00

* $90-$AD  the CoCo 1/2's sound engine (src/coco2/snd2a.asm)
* $B0-$D1  the CoCo 3's (src/coco3/snd3a.asm)
