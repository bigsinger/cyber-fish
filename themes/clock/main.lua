-- 0..2 原始本地时分秒，3..6 四根灯管，7..8 秒数，9 星期，10 显示模式，11 秒表标志。
-- 视觉状态每次进入都重建。计时状态只在本次场景内存活，不读写主机时间。
local peek, expires, running, base, started = 0, 0, nil, 0, 0

local function pair(index, n)
    set(index, n // 10)
    set(index + 1, n % 10)
end

local function elapsed(t)
    local n = base
    if running then n = n + (t - started) end
    if n < 0 then return 0 end
    if n >= 5999000 then
        running = false
        base = 5999000
        return base
    end
    return n
end

function on(event, x, y, tick)
    local h, m, s, month, day, week, year = walltime()
    local now = elapsed_ms()
    local feedback
    if event == 9 or not h then
        peek, running = 0, nil
    end
    if event == 10 then
        if y < 65 then event = 7
        elseif y > 167 then
            if x < 86 then event = 2
            elseif x < 154 then event = 6
            elseif running == nil then event = 4
            else event = 5 end
        elseif x < 116 then event = 0
        else event = 1 end
        feedback = event
    end
    if not h then
        for i = 0, 2 do set(i, 255) end
        for i = 3, 8 do set(i, 10) end
        set(9, 7)
        set(10, 0)
        set(11, 0)
        return feedback
    end

    set(0, h)
    set(1, m)
    set(2, s)
    set(9, week)
    if event < 4 then
        peek, expires = event + 1, now + 7000
    elseif event == 4 then
        peek, running, base, started = 0, true, 0, now
    elseif event == 5 then
        peek = 0
        if running then
            base, running = elapsed(now), false
        else
            if running == nil or base >= 5999000 then base = 0 end
            started, running = now, true
        end
    elseif event == 6 then
        peek, running = 0, nil
    end
    if now >= expires then peek = 0 end
    local mode, left, right, sec = 1, h, m, s
    if peek == 1 then
        mode, left, right = 7, month, day
    elseif peek == 2 then
        mode, left = h < 12 and 2 or 3, (h + 11) % 12 + 1
    elseif peek == 3 then
        mode, left, right = 8, year // 100, year % 100
    elseif peek == 4 then
        -- 当前这秒尚未结束。午夜恰好是新的一天，剩余 24 小时。
        local rest = 86400 - h * 3600 - m * 60 - s
        mode, left, right, sec = 4, rest // 3600, rest // 60 % 60, rest % 60
    elseif running ~= nil then
        local n = elapsed(now) // 1000
        mode, left, right = running and 5 or 6, n // 60, n % 60
    end
    pair(3, left)
    pair(5, right)
    pair(7, sec)
    set(10, mode)
    set(11, running == nil and 0 or (running and 1 or 2))
    return feedback
end
