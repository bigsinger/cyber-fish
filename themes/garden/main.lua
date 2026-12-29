-- 0 生长、1 水分、2 累计采花、3 花种、4 肥效秒数、5 授粉
-- 6 日照秒数、7 生长计时、8 图集阶段、9 点击反馈、10 花篮秒数、11 最近一次收获是否成功
local function percent(n)
    if n > 100 then return 100 end
    if n < 0 then return 0 end
    return n
end

function on(event, x, y, tick)
    local growth, water = get(0), get(1)
    local feedback
    if event == 10 then
        -- 点盆土补水，点花朵照料。盛开后点花授粉，再点一次采花。
        set(9, 3)
        if y >= 156 then
            feedback = 0
            water = water + 18
            growth = growth + 3
        elseif growth >= 100 and get(5) == 1 then
            event, feedback = 3, 3
        elseif growth >= 70 then
            event, feedback = 2, 2
        else
            feedback = 7
            if water > 0 then growth = growth + 5 end
        end
    end
    if event == 0 then
        growth = growth + 6
    elseif event == 1 then
        if water > 0 then growth = growth + 10 end
    elseif event == 2 then
        if growth >= 70 then
            set(5, 1)
            growth = growth + 10
        elseif water > 0 then
            growth = growth + 3
        end
    elseif event == 3 then
        set(11, 0)
        if growth >= 100 then
            set(2, get(2) + 1 + 2 * get(5))
            set(11, 1)
            set(10, 8)
            growth = 0
            set(5, 0)
            set(4, 0)
            set(6, 0)
        end
    elseif event == 4 then
        set(3, (get(3) + 1) % 3)
        growth = 0
        water = 65
        set(4, 0)
        set(5, 0)
        set(6, 0)
    elseif event == 5 then
        growth = growth + 12
    elseif event == 6 then
        if growth >= 70 and rand(4) == 0 then set(5, 1) end
        if water > 0 then growth = growth + 4 end
    elseif event == 8 then
        local elapsed = (get(7) + 1) % 15
        set(7, elapsed)
        if water > 0 then
            if elapsed % 3 == 0 then growth = growth + 1 end
            if get(4) > 0 then growth = growth + 2 end
            if get(6) > 0 then growth = growth + 2 end
            if elapsed % 5 == 0 then water = water - 1 end
        end
        set(4, get(4) - 1)
        set(6, get(6) - 1)
    end
    growth = percent(growth)
    set(0, growth)
    set(1, percent(water))
    local stage = 0
    if growth >= 100 then stage = 4
    elseif growth >= 70 then stage = 3
    elseif growth >= 45 then stage = 2
    elseif growth >= 20 then stage = 1 end
    if stage >= 2 then stage = stage + 3 * get(3) end
    set(8, stage)
    -- 仅点击时告知引擎播放何种动作。照料数值已经结算。
    if feedback ~= nil then return feedback end
end
