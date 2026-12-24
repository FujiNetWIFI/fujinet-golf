*
* bufs2.asm -- the CoCo 1/2's big buffers, out of the low core: the scene's
* rows as they came and what is under each thing that moves
* (src/coco/view.c). None is cleared at
* start-up: each is written before it is read.
*
        export  _vw_scene,_ov_save

        section hibss,bss
_vw_scene       rmb     2048    ; SCENE_MAX (src/coco/cocodraw.h)
_ov_save        rmb     649     ; S_ALL (src/coco/view.c)
