-- 位图按距日次序记录，重扫同一颗不会重复计数。
local axes = {32,43,55,64,86,94,106,116}
local phase = {91,193,11,134,177,51,241,112}
local periods = {12,20,30,30,60,60,60,60}

-- 宿主没有数学库。用半周有理逼近重算目标位置，时钟取本秒中点。
local function sine(f)
    local u = f % 1
    local sign = 1
    if u >= .5 then u = u - .5 sign = -1 end
    local z = 2*u*(1-2*u)
    return sign*16*z/(5-4*z)
end

local function nearest(x,y,t)
    local best,which = 361,0
    local seconds = elapsed_ms and elapsed_ms()/1000 or t+.5
    for i = 1,8 do
        local f = phase[i]/256 + seconds/periods[i]
        local c,s = sine(f+.25),sine(f)
        local dx = x-120-axes[i]*(.866*c+.37*s)
        local dy = y-119-axes[i]*(-.5*c+.641*s)
        local d = dx*dx+dy*dy
        if d < best then best,which = d,i end
    end
    return which
end

local function known(i)
    return (get(4) & (1 << (i-1))) ~= 0
end

local function missing(start)
    for n = 0,7 do
        local i = 1+(start+n-1)%8
        if not known(i) then return i end
    end
    return start
end

local function target(i)
    set(3,i)
    set(10,4)
    set(11,i)
end

local function record(i)
    if not known(i) then
        set(4,get(4) | (1 << (i-1)))
        set(1,get(1)+1)
    end
end

local function charge(delta)
    local n = get(0)+delta
    if n > 100 then n = 100 end
    set(0,n)
end

function on(e,x,y,tick)
    local click = e == 10
    if click then
        local dx,dy = x-120,y-119
        if dx*dx+dy*dy <= 19*19 then
            e = 3
        elseif y >= 220 then
            e = 7
        else
            local i = nearest(x,y,tick)
            if i == 0 then e = 1
            else set(3,i) e = 2 end
        end
    end
    local i = get(3)
    if e == 0 then
        target((i+6)%8+1)
    elseif e == 1 then
        target(i%8+1)
    elseif e == 2 then
        target(i)
        if not known(i) and (get(0) >= 12 or get(7)>0) then
            if get(7)==0 then charge(-12) end
            record(i)
            if get(8)>0 then record(missing(i)) end
        end
    elseif e == 3 then
        charge(36)
    elseif e == 4 then
        if get(5)>0 then
            set(5,1)
        elseif get(0)>=18 and get(1)<8 then
            charge(-18)
            set(6,missing(i))
            set(5,8)
            target(get(6))
        end
    elseif e == 5 then
        set(7,15)
        set(9,30+rand(14))
    elseif e == 6 then
        set(8,8)
    elseif e == 7 then
        if get(1)==8 then
            set(2,get(2)+1)
            set(1,0)
            set(4,0)
            set(5,0)
            charge(50)
            set(10,0)
            set(11,0)
        else
            target(missing(i))
        end
    elseif e == 8 then
        charge(2)
        if get(5)==1 then
            local n = missing(get(6))
            if get(1)<8 then record(n) target(n) end
        end
        set(5,get(5)-1)
        set(7,get(7)-1)
        if get(7)==8 then set(7,0) end
        set(8,get(8)-1)
        set(9,get(9)-1)
        if get(9)==0 then
            set(7,7)
            set(9,30+rand(14))
        end
        set(10,get(10)-1)
        if get(10)==0 then set(11,0) end
    end
    if click then return e end
end
