-- 未校时则等待。按分钟对齐设备时钟，跨天和短暂校时不重复触发。
local previous, report
local sounds = {["气泡"]=2, ["木鱼与寺钟"]=9, ["流星"]=6}

local function allowed(hour)
    local first, last = box.get("first"), box.get("last")
    if first <= last then return first <= hour and hour <= last end
    return hour >= first or hour <= last
end

local function notify()
    if box.get("note") then box.message(4) end
    local sound = sounds[box.get("tone")]
    if sound then box.sound(sound) end
end

local function plan(canRing)
    if not box.get("enabled") then
        box.timer(0, false)
        box.status("整点提醒已关闭")
        return
    end
    local h, m, s, weekday, year, month, day = box.clock()
    if not h then
        box.status("等待设备校时")
        box.timer(30000, false)
        return
    end
    local stamp = (((year * 12 + month) * 32 + day) * 24 + h)
    if canRing and m == 0 and s < 10 and stamp ~= previous and allowed(h) then
        previous, report = stamp, h
        notify()
    end
    local step = 1
    while step < 24 and not allowed((h + step) % 24) do step = step + 1 end
    local prefix = report and ("上次 " .. report .. " 点 · ") or ""
    box.status(prefix .. "下次 " .. (h + step >= 24 and "明天 " or "") .. ((h + step) % 24) .. " 点")
    box.timer((60 - s) * 1000, false)
end

function on_event(event, key)
    if event == "stop" then
        box.timer(0, false)
    elseif event == "button" and key == "test" then
        notify()
        if box.get("note") or sounds[box.get("tone")] then
            box.status("已请求提醒 · 整点计划保持不变")
        else
            box.status("试报成功 · 文字和提示音都已关闭")
        end
    elseif event == "start" or event == "change" or event == "timer" then
        plan(event == "timer")
    end
end
