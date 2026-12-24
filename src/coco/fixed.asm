*
* fixed.asm -- what lives at the same address in both CoCo programs: the
* clock and the test hook, so that a rig (tools/cocosim) drives either
* alike, the answer to the monitor question (asked once a power-on: it is
* still here when the lobby brings the game back), and the link's ring.
* Section fixed, a bss at $0EF0 (src/coco/golf{2,3}.link): the top of the
* direct page ($0E00-$0EFF) and the page after, never in a file.
*
        section fixed,bss

        export  _frame_count,_vbi_count,_coco_swap,_coco_asked
        export  _inp_hook,_inp_hook_dir,_inp_hook_btn,_inp_hook_key
        export  _nst_ring

_frame_count    rmb     2       ; jiffies since boot
_vbi_count      rmb     1       ; +1 each field: the script's clock
_inp_hook       rmb     1       ; the test hook (src/coco/input.c)
_inp_hook_dir   rmb     1
_inp_hook_btn   rmb     1
_inp_hook_key   rmb     1
_coco_swap      rmb     1       ; the CoCo 3's monitor: 1 composite
                rmb     6
_coco_asked     rmb     2       ; $C33C once the question has been answered (power-on: not)
_nst_ring       rmb     256     ; $0F00: the link's ring (src/coco/nstrans.c)
