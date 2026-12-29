"""制作 3.4 离线自检包。只创建文件，不连接设备。任一项不符时保留灭灯状态。"""
import argparse
from pathlib import Path
from test_scene_pack import sample, scene_pack

PROGRAM = b"""
local api = scene
local state = api.state
function on_enter()
    state.set(0,0)
    local c = sys.capabilities()
    local v = api.sys.info()
    if c.apiVersion=="3.4" and c.width==240 and c.height==240 and
       c.panel=="st7789" and c.scx1 and c.fx01 and c.stateSlots==12 and
       not c.net and v.appId=="test.scn34" and v.luaUsedBytes>0 and
       v.luaLimitBytes==98304 and v.spiHz>0 and v.brightnessSupported and
       sys.budget(8192)==8192 then
       state.set(0,1)
    end
end
function on_tick()
    local v = sys.info()
    state.set(1,api.math.round(v.presentFps))
    state.set(2,v.freeDramKB)
end
"""


def build():
    meta, scene, backgrounds, atlas = sample()
    meta.update(id="test.scn34", name="引擎自检")
    scene.update(labels=["能力通过", "实屏帧率", "可用内存"], rules=[], autoMask=0, clickOp=255)
    return scene_pack.build(meta, scene, backgrounds, atlas, lua=PROGRAM)


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    args=parser.parse_args()
    args.out.write_bytes(build())
    print("3.4 自检包", args.out, args.out.stat().st_size, "B")
