*
* bufs3.asm -- the CoCo 3's big buffers, out of the low core: the scene's
* rows as they came and what is under each thing that moves
* (src/coco/view.c). None is cleared at
* start-up: each is written before it is read.
*
        export  _vw_scene,_ov_save

        section midbss,bss
_vw_scene       rmb     3072    ; SCENE_MAX (src/coco/cocodraw.h)

        section hibss,bss
_ov_save        rmb     2207    ; S_ALL (src/coco/view.c)
