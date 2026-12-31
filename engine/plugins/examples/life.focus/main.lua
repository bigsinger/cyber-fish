-- 使用经过时间计算剩余量。服务刚启动时没有定时器，也不播放任何提示。
local phase, paused, remaining, last, round = nil, false, 0, 0, 0
local focus, rest, rounds
local sounds = {["气泡"]=2, ["木鱼与寺钟"]=9, ["流星"]=6}

local function draw()
    if not phase then
        box.status("准备就绪 · " .. box.get("focus") .. " 分钟 × " .. box.get("rounds") .. " 轮")
        return
    end
    local seconds = (remaining + 999) // 1000
    box.status((paused and "暂停 · " or "") .. phase .. " " .. round .. "/" .. rounds
        .. " · 剩余 " .. (seconds // 60) .. " 分 " .. (seconds % 60) .. " 秒")
end

local function finish()
    phase, paused = nil, false
    box.timer(0, false)
end

local function notify()
    if box.get("note") then
        -- 休息时用「生活关怀」，开始下一轮或全部完成时用「为自己加油」。
        box.message(phase == "休息" and 4 or 2)
    end
    local sound = sounds[box.get("tone")]
    if sound then box.sound(sound) end
end

local function advance()
    local now = box.now()
    remaining = remaining - ((now - last) % 4294967296)
    last = now
    if remaining <= 0 then
        if phase == "休息" then
            round, phase, remaining = round + 1, "专注", focus
        elseif round < rounds then
            phase, remaining = "休息", rest
        else
            finish()
            notify()
            box.status("本组完成 · 共专注 " .. (rounds * focus // 60000) .. " 分钟")
            return
        end
        notify()
    end
    draw()
end

function on_event(event, key)
    if event == "stop" then
        finish()
    elseif event == "start" or event == "change" then
        draw()
    elseif event == "button" and key == "begin" then
        focus, rest = box.get("focus") * 60000, box.get("rest") * 60000
        rounds = box.get("rounds")
        phase, paused, remaining, last, round = "专注", false, focus, box.now(), 1
        box.timer(1000, true)
        draw()
    elseif event == "button" and key == "pause" then
        if not phase then box.status("请先开始新一组") return end
        if not paused then advance() end
        if not phase then return end
        paused, last = not paused, box.now()
        box.timer(paused and 0 or 1000, not paused)
        draw()
    elseif event == "button" and key == "reset" then
        finish()
        draw()
    elseif event == "timer" and phase and not paused then
        advance()
    end
end
