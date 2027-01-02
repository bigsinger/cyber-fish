.section .rodata.ldata,"a",@progbits
.balign 4
.global lv_weights
lv_weights:
.incbin "lvdou.lvd"
.balign 4
.global lv_zh
lv_zh:
.incbin "zh.bin"
.asciz "CyberBox: di404/lvdou-tts 2f427a5, BZNSYP non-commercial; mozillazg/pinyin-data 5294a27"
.incbin "LICENSE.lvdou"
.incbin "MODEL_LICENSE.md"
.incbin "LICENSE.pinyin"
