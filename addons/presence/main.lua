-- 仅比较当前家庭网络的接收强度。信号起伏可能来自干扰，不能判断房内是否有人。
local bars = {'▁','▂','▃','▄','▅','▆','▇','█'}
local function age(t, p) return (t-p) & 0xffffffff end
local function min(a,b) return a<b and a or b end
local function abs(v) return v<0 and -v or v end

-- 每点 7 位，0 表示缺样，1 到 101 表示有效值。短表与长表都用固定容量。
local pack = (1 << 36) ~= 0 and 8 or 4
local function series(seconds, n)
  local r = {span=seconds*1000, phase=0, sum=0, duration=0, head=0, used=0}
  r.size = ((n+pack-1)//pack)*pack
  for i=1,r.size//pack do r[i]=0 end
  return r
end
local live, hour, day = series(1,60), series(3,1200), series(60,1440)
-- 两个总览直接按有效时长积分，不重复平均已经取整的点。
local short, long = series(180,20), series(4320,20)
local function put(r, code)
  local k, shift = r.head//pack+1, 7*(r.head%pack)
  r[k] = (r[k] & ~(127 << shift)) | (code << shift)
  r.head = (r.head+1)%r.size
end
local function mean(r)
  if r.duration==0 then return 0 end
  return 1+(r.sum + r.duration//2)//r.duration
end
local function advance(r, elapsed, value)
  local span = r.span
  if value then
    local n = min(elapsed, span-r.phase)
    r.sum, r.duration = r.sum+value*n, r.duration+n
  end
  local count = (r.phase + elapsed)//span
  r.phase = (r.phase + elapsed)%span
  if count==0 then return end
  if count>r.size then
    r.head,r.used=0,0
  else
    put(r,mean(r))
    r.used=min(r.size,r.used+count)
    count=count-1
    -- 长时间未调度时，整字清除间隔，避免逐秒追赶。
    while count>0 and r.head%pack~=0 do put(r,0);count=count-1 end
    while count>=pack do
      r[r.head//pack+1]=0
      r.head=(r.head+pack)%r.size
      count=count-pack
    end
    while count>0 do put(r,0);count=count-1 end
  end
  r.sum,r.duration=0,0
  if value then r.sum,r.duration=value*r.phase,r.phase end
end
local function integrate(dt, value)
  advance(live,dt,value)
  advance(hour,dt,value)
  advance(day,dt,value)
  advance(short,dt,value)
  advance(long,dt,value)
end

local function point(r, back)
  if r.phase>0 then
    if back==0 then return mean(r) end
    back=back-1
  end
  if back>=r.used then return 0 end
  local pos=(r.head-back-1)%r.size
  return (r[pos//pack+1] >> (7*(pos%pack))) & 127
end
local cells={}
local function line(r, back)
  for i=19,0,-1 do
    local v
    if r==live then
      -- 60 秒按每三格取峰，避免总览掩盖短促扰动。
      v=point(r,i*3)
      for j=i*3+1,i*3+2 do
        local x=point(r,j)
        if x>v then v=x end
      end
    else v=point(r,i+back) end
    cells[20-i]=v==0 and '·' or bars[((v-1)*8)//101+1]
  end
  local a=cells[1]..cells[2]..cells[3]..cells[4]..cells[5]
  local b=cells[6]..cells[7]..cells[8]..cells[9]..cells[10]
  local c=cells[11]..cells[12]..cells[13]..cells[14]..cells[15]
  local d=cells[16]..cells[17]..cells[18]..cells[19]..cells[20]
  return a..b..c..d
end

-- 10 秒校准。只用平稳时的样本更新背景门槛，不让单个异常峰抬高整段阈值。
local bins, n, started, learned, base, floor = {}
local previous, score, votes, lastHit, pulse
local gain, daily, detail, offset
local function clear()
  n=0
  for i=0,31 do bins[i]=0 end
end
local function calibrate()
  clear()
  previous, started, base, score, votes, lastHit, pulse = nil,nil,nil,nil,0,nil,nil
end
local function quantile(rank)
  for i=0,31 do
    rank=rank-bins[i]
    if rank<=0 then return i end
  end
  return 31
end
local function learn(t,diff)
  local i=min(diff,31)
  bins[i], n = bins[i]+1,n+1
  if not base then
    if n<16 or age(t,started)<10000 then return end
  elseif n<60 and (n<24 or age(t,learned)<12000) then return end
  local mid, high=quantile((n+1)//2),quantile((3*n+3)//4)
  local clean=n
  for j=3*high-2*mid+3,31 do clean=clean-bins[j] end
  floor=quantile((clean*9+9)//10)
  local target=high+(high-mid)+mid//2+2
  if target<3 then target=3 end
  if not base then base=target
  elseif base<target then base=base+1
  elseif base>target then base=base-1 end
  learned=t
  clear()
end
local function detect(t,rssi)
  if not rssi then
    if previous then calibrate() end
    return '等待家庭 Wi-Fi'
  end
  local diff = previous and abs(rssi-previous)
  previous=rssi
  if not started then started=t end
  if not base then
    if diff then learn(t,diff) end
    if not base then return '校准 '..min(99,age(t,started)//100)..'%' end
  end
  local gate=(base*gain+5)//10
  if gate<=floor then gate=floor+1 end
  if gate<2 then gate=2 end
  local power=min(100,diff*55//gate)
  score=(2*(score or 0)+power+(power>0 and 1 or 0))//3
  local over=diff>=gate
  votes=((votes<<1)|(over and 1 or 0))&63
  local bits,hits=votes,0
  while bits>0 do bits=bits&(bits-1);hits=hits+1 end
  if over then
    pulse=t
    if hits>=3 then lastHit=t end
  end
  if lastHit and age(t,lastHit)<2300 then return '反复扰动' end
  learn(t,diff)
  if pulse and age(t,pulse)<900 then return '短暂波动' end
  return '信号平稳'
end

local last, report, message, state
local function notify(t, label)
  local first = previous and ('RSSI '.. previous ..' dBm · '..label) or label
  if score then first=first..' '..score..'/100' end
  local prefix= daily and '24h' or '1h'
  local graph
  if detail then
    local minutes=daily and min(1420,offset) or min(59,offset)
    graph=line(daily and day or hour,daily and minutes or minutes*20)
    prefix=(daily and '1m' or '3s')..' -'..minutes..'m'
  else graph=line(daily and long or short,0) end
  local text=first..'\n60s '..line(live,0)..'\n'..prefix..' '..graph
  if text~=message then message=text;box.status(text) end
  report,state=t,label
end

local function settings()
  local s=box.get('sensitivity')
  gain=s=='高' and 7 or s=='低' and 14 or 10
  daily=box.get('range')=='24 小时'
  detail=box.get('detail')
  offset=box.get('offset')
  report=nil
end
function on_event(event,key)
  if event=='start' then
    settings()
    calibrate()
    box.timer(400,true)
    box.status('等待家庭 Wi-Fi · 初次校准请保持环境平稳约 10 秒')
  elseif event=='change' then
    settings()
    if key=='sensitivity' then votes,lastHit,pulse=0,nil,nil end
  elseif event=='button' and key=='calibrate' then
    calibrate()
    report=nil
  elseif event=='timer' then
    local t=box.now()
    if last then
      local dt=age(t,last)
      local held=min(dt,800)
      integrate(held,score)
      if dt>held then integrate(dt-held,nil) end
      if dt>=1500 then calibrate() end
    end
    last=t
    local label=detect(t,box.system('rssi'))
    if not report or age(t,report)>=1000 or label~=state then notify(t,label) end
  end
end
