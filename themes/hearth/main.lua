-- 0 炉温、1 火力、2 木柴、3 留炭剩余秒、4 风门加速秒、5 燃料计时、6 彩焰秒
local function limit(x)
    if x > 100 then return 100 end
    if x < 0 then return 0 end
    return x
end

function on(event, x, y, tick)
    local temp, fire, fuel = get(0), get(1), get(2)
    local rest, wind, clock, blue = get(3), get(4), get(5), get(6)
    local feedback
    if event == 10 then
        if y < 74 then
            if x < 120 then event = 3 else event = 6 end
        elseif y > 184 then
            if x < 80 then event = 4
            elseif x > 159 then event = 5
            else event = 7 end
        elseif x < 80 then event = 0
        elseif x > 159 then event = 2
        else event = 1 end
        feedback = event
    end
    if event < 4 or event == 6 then rest = 0 end
    if event == 0 then
        fuel, fire, wind = fuel + 30, fire + 33, 16
    elseif event == 1 then
        fire, wind = 100, 24
        fuel = fuel - 2
    elseif event == 2 then
        fire, temp, wind = fire + 26, temp + 6, 9
    elseif event == 3 then
        fire, fuel, wind = fire + 42, fuel + 9, 12
    elseif event == 4 then
        temp, fire = temp - 8, fire - 4
    elseif event == 5 then
        temp, fuel = temp - 4, fuel - 3
    elseif event == 6 then
        -- 分区点击没有编号 6 的规则事件，直接写入秒数。每秒减一由规则完成。
        blue, fire = 11, fire + 10
    elseif event == 7 then
        rest, wind, fire, blue = 45, 0, 12, 0
    elseif event == 8 then
        local goal = 53 + fuel // 3
        if rest == 0 then clock = clock + 1 end
        if rest > 0 then
            goal = 12
            rest = rest - 1
        elseif wind > 0 then
            wind = wind - 1
            goal = 92 + rand(9)
            clock = clock + 2
        elseif fuel == 0 then
            goal = 18
        end
        if clock >= 22 then
            clock = 0
            fuel = fuel - 1
        end
        if fire < goal then fire = fire + 2
        elseif fire > goal then fire = fire - 1 end
        if temp < fire then temp = temp + 1
        elseif temp > fire then temp = temp - 1 end
    end
    set(0, limit(temp))
    set(1, limit(fire))
    set(2, limit(fuel))
    set(3, rest)
    set(4, wind)
    set(5, clock)
    set(6, blue)
    if feedback ~= nil then return feedback end
end
