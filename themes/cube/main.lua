-- 3～5 为姿态，6～8 为转速，128 是静止。速度单位为每秒 1/256 圈。
-- 切换旋转轴时重算起始角，避免物体突然跳回原点。
local axis = {{6,17,2},{0,1,0},{1,0,0},{0,0,1},{14,12,18}}
local function turn(speed, mode)
    local t = elapsed_ms() % 256000
    for k=1,3 do
        local r=axis[mode][k]
        if mode==1 or mode==5 then
            r=(r*speed+8)//17
        else
            r=r*speed
        end
        local v=get(5+k)-128
        set(2+k,(get(2+k)+((v-r)*t+500)//1000)%256)
        set(5+k,128+r)
    end
    set(0,speed<0 and -speed or speed)
    set(1,mode)
end

local pulse=0
local function surface()
    local detail=get(10)==0 and 7 or 3
    set(11,detail+pulse*8)
end

function on(e,x,y,tick)
    if e==9 then
        pulse=0
        surface()
        return
    end
    if e==8 then
        if pulse>0 then pulse=pulse-3;surface() end
        return
    end
    if e==10 then
        if y>181 then e=6
        elseif x<77 then e=1
        elseif x>163 then e=0
        elseif y<72 then e=3
        else e=5 end
    end
    local mode=get(1)
    local speed=get(0)
    if get(6)<128 or get(7)<128 or get(8)<128 then speed=-speed end
    if e==0 then
        local sign=speed<0 and -1 or 1
        local a=get(0)
        turn(sign*(a<16 and 17 or a<25 and 32 or a<45 and 56 or 8),mode)
    elseif e==1 then
        turn(-speed,mode)
    elseif e==2 then
        turn(speed,mode%5+1)
    elseif e==3 then
        local z=get(2)
        z=z<95 and 100 or z<110 and 122 or 76
        set(2,z)
        set(9,z)
    elseif e==4 then
        local a=get(10)
        set(10,a==0 and 255 or a==255 and 156 or 0)
        surface()
    elseif e==5 then
        pulse=9
        surface()
    elseif e==6 then
        turn(speed,5)
        for k=3,5 do set(k,rand(256)) end
    elseif e==7 then
        turn(17,1)
        set(3,(235-(6*elapsed_ms()//1000))%256)
        set(4,(30-(17*elapsed_ms()//1000))%256)
        set(5,(4-(2*elapsed_ms()//1000))%256)
        set(2,100);set(9,100);set(10,156)
        pulse=0
        surface()
    end
    return e
end
