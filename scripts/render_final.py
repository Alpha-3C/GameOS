"""Render the continuous LIVE take + test outputs. Run after capture_final.py.
Host needs Pillow, FFmpeg with libx264, and CJK fonts. Linux env vars:
GAMEOS_FONT=... GAMEOS_BOLD=... GAMEOS_MONO=... python3 scripts/render_final.py
Only the sound card output of the captured guest is used as audio.
"""
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import bisect, os, json, subprocess, re
from functools import lru_cache

base=Path('build/final')
cap=json.loads((base/'capture.json').read_text())
events=cap['events']
out=Path('demo.mp4')
regular=os.getenv('GAMEOS_FONT','C:/Windows/Fonts/msyh.ttc')
bold=os.getenv('GAMEOS_BOLD','C:/Windows/Fonts/msyhbd.ttc')
mono=os.getenv('GAMEOS_MONO','C:/Windows/Fonts/consola.ttf')
bg='#091522'; panel='#102438'; line='#284256'; white='#F3F7FB'
dim='#A0B8CB'; mint='#58E9C1'; gold='#FFCE70'; fore='#13243B'
w,h,rate=1280,720,20
@lru_cache(None)
def face(f,z):
    return ImageFont.truetype(f,z)
def tx(x,y,s,z,c=white,f=regular,maxw=None):
    font=face(f,z)
    if maxw:
        while font.getlength(s)>maxw:
            z-=1
            font=face(f,z)
    d.text((x,y),s,font=font,fill=c,anchor='lt')
def box(x,y,w,h,c=panel):
    if w>0: d.rectangle((x,y,x+w-1,y+h-1),fill=c)
def begin():
    global im,d
    im=Image.new('RGB',(w,h),bg)
    d=ImageDraw.Draw(im)
def use(a):
    global im,d
    im=a.copy()
    d=ImageDraw.Draw(im)
def logo(x,y):
    for r,pat in enumerate(('111','100','101','111')):
        for j,v in enumerate(pat):
            if v=='1':box(x+7*j,y+7*r,6,6,mint)
def head(name,detail):
    logo(24,12)
    tx(56,16,'GameOS',23,white,mono)
    tx(175,15,name,20,dim,bold)
    tx(940,16,detail,20,mint,mono,305)
def caption(s):
    box(0,661,w,59,panel)
    box(23,679,4,23,mint)
    tx(43,677,s,25,white,regular,1204)

# Offsets are seconds from PLAY: ready. Each caption describes the running guest.
cues=[
(0,'内核启动','E3   GPAK','串口显示 GPAK 挂载 4 项资源。内核按名称读取 ROM、音乐、点阵字体和帧率。'),
(4,'进入游戏','Javreak-Out','回车进入标题页，再按 Z。屏幕取自 PL111，右侧按键来自实际注入的 QMP 事件。'),
(9,'独立音轨','48 kHz PCM','后台线程准备 PCM 数据，播放线程送入 PL041。声音取自这次 QEMU 运行的音频设备。'),
(14,'移动挡板','PL050  键盘','脚本按球的位置发送左右键。PL050 驱动接收扫描码，mGBA 逐帧读取输入。'),
(18,'并发运行','单核抢占','游戏和音乐轮流使用同一个 CPU。定时器中断让播放线程及时补充音频。'),
(21.5,'音乐开关','M   暂停','按 M 暂停音乐。听到静音时，挡板和球仍在运动。'),
(25,'音乐开关','M   继续','再次按 M，从原来的采样位置继续。游戏不需要重新启动。'),
(28.5,'即时存档','E5   F5','F5 保存模拟器状态和原生画面。记住此刻的球、挡板和砖块。'),
(33.5,'即时读档','E5   F9','F9 返回刚才存档的那一帧。串口的 slot_frame 和 slot_image 可核对，音乐继续。'),
(38,'时间回溯','E6   按住 R','每 15 帧留一份快照。按住 R，沿着快照倒退，松开后从选中的位置继续。'),
(41.5,'历史分支','12 MiB  环形池','22 个槽循环复用，最多回看约 5.5 秒模拟时间。已经放弃的未来不会重新播放。'),
(44.5,'性能监控','E2   F1','F1 显示内核堆、空闲页、音频水位 Q 和各线程的累计 CPU 时间占比。'),
(48.5,'增加压力','E1   F3','F3 让忙循环持续竞争 CPU。HUD 右上角出现 LOAD，目前使用轮转调度 RR。'),
(52.5,'固定优先级','E1   F2','F2 切换到 FIXED，优先分配时间给就绪的音乐线程。'),
(56.5,'水位反馈','E1   F2','再按 F2 切到 FEEDBACK。音频只剩 2 块时优先补充，达到 6 块时停止加速。'),
(60.5,'导出时间线','E2   F3 / F4','F3 撤销压力。F4 冻结并导出最近 512 个事件，用于分析中断、切换、唤醒和帧。'),
(65.5,'暂停菜单','Esc','F1 收起性能面板。Esc 暂停游戏，操作系统仍会响应方向键，音乐照常播放。'),
(70,'菜单导航','方向键','用上下键选择继续、重新开始、存档、读档、音乐和退出系统。'),
(73.5,'继续游戏','Esc','Esc 返回游戏。对照串口中 menu_open 和 menu_closed 的模拟帧编号。'),
(76.5,'游戏重开','F11','F11 只恢复初始游戏状态。手动存档和音乐进度仍然保留。'),
(81.5,'录制输入','E4   F6','F6 从固定初始状态开始录制。保存的是输入变化发生的帧号和按键状态。'),
(86,'记录变化','Enter / Z','再次进入游戏。每 60 个模拟帧，对原生画面计算一次摘要，作为回放检查点。'),
(92,'录制操作','PL050  键盘','记录同一段真实操作，可以让不同调度策略在相同游戏进度下接受测试。'),
(97,'录制操作','输入变化','方向键持续按住时只记一次变化。F7 停止录制，串口输出帧数和变化次数。'),
(103,'确定性回放','E4   F8','F8 恢复相同的初始快照。接下来控制游戏的是录制数据，右侧不再有现场方向键。'),
(109,'按帧注入','回放进行中','将按键注入原来的模拟帧。即使运行速度改变，按键仍对应相同的游戏进度。'),
(115,'画面校验','每 60 帧','对比串口中的 checkpoint 与 pixels。摘要取自游戏原生画面，不包含 HUD。'),
(121,'回放结果','first_diff','串口在回放结束时报告 first_diff。数值为 0 表示所有采样检查点都匹配。'),
(130,'退出确认','Esc / Enter','Esc 打开菜单，向上选中退出。内存存档会随关机丢失，所以需要再按一次回车。'),
(135.8,'取消关机','Esc','按 Esc 取消。接下来的独立测试会验证客户机能主动关闭 QEMU。')]
def emit(seconds=0):
    data=im.tobytes()
    for _ in range(max(1,round(seconds*rate))): pipe.stdin.write(data)
pipe=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','rawvideo',
 '-pixel_format','rgb24','-s','1280x720','-r',str(rate),'-i','-','-i',str(base/'device.wav'),
 '-af','adelay=16000:all=1,apad','-shortest','-c:a','aac','-b:a','192k','-c:v','libx264',
 '-pix_fmt','yuv420p','-crf','15','-threads','5','-preset','veryfast','-movflags','+faststart',str(out)],stdin=subprocess.PIPE)
begin()
head("GameOS","01   /   ARM  +  QEMU")
box(56,140,80,6,mint)
tx(50,184,'GameOS',112,white,bold)
tx(55,342,'在自制 ARM 内核上玩游戏',42,mint,bold)
tx(57,432,'ARM Cortex-A9    /    QEMU',30,white)
tx(57,540,'裸机启动   ·   抢占式调度   ·   GBA 模拟   ·   独立音频',24,dim)
for y in range(5):
    for x in range(6):
        if y<3 or (x+y)%3: box(786+x*70,165+y*39,64,32,[mint,'#42BEBC','#3395AD','#476F96','#375275'][y])
box(856,502,165,15,mint); box(1019,421,22,22,white)
caption("自制内核运行 mGBA 0.10.5 和 Javreak-Out，后台独立播放 PCM 音乐。")
emit(8)
begin()
head("开发环境和启动参数","02   /   BOOT")
tx(52,98,"QEMU 直接加载 ARM 内核",46,white,bold)
tx(55,192,"Docker  /  Ubuntu 24.04     ·     ARM GCC 13.2.1     ·     Cortex-A9 单核     ·     128 MiB RAM",25,dim)
box(52,270,1176,319)
tx(85,304,cap['version'],22,mint,mono)
tx(85,362,'$ '+' '.join(cap['command'][:11]),24,white,mono)
tx(110,409,' '.join(cap['command'][11:13]),24,white,mono)
tx(110,456,' '.join(cap['command'][13:15]),24,white,mono,1080)
tx(85,535,"本次启动命令节选   /   PL111 屏幕采集   /   QMP 模拟键盘   /   PL041 同次录音",21,dim)
caption("接下来连续录制同一次 QEMU 运行。右侧显示键盘输入和串口摘录，音轨来自虚拟声卡。")
emit(8)
times=[ev[0] for ev in events]
log=[]
last_key=''; last_time=0
idx=0
old=-1
for n in range(round(cap['length']*rate)):
    t=n/rate
    j=max(0,bisect.bisect_right(times,t)-1)
    while idx<=j:
        tm,held,lines=events[idx]
        if held:
            last_time=tm
            last_key=' + '.join({'ret':'ENTER'}.get(k,k.upper()) for k in held)
        log.extend(l for l in lines if not l.startswith(('down=','up=','event=','overwrite=')))
        idx+=1
    k=bisect.bisect_right([r[0] for r in cues],t)-1
    if k!=old:
        begin()
        head('连续实录    /    ARM QEMU','03   /   LIVE')
        box(940,52,316,600)
        box(958,80,32,5,mint)
        tx(958,106,cues[k][1],34,white,bold)
        tx(958,164,cues[k][2],22,mint,bold,273)
        tx(958,232,'QMP   /   最近按键',18,dim)
        box(958,264,278,49,fore)
        tx(958,357,'UART   /   串口摘录',18,dim)
        caption(cues[k][3])
        template=im.copy()
        old=k
    use(template)
    with Image.open(base/f'{j+1:05}.png') as pic:
        im.paste(pic.resize((900,600),Image.Resampling.NEAREST),(24,52))
    tx(1152,15,f'{int(t)//60:02}:{int(t)%60:02}',22,white,mono)
    tx(970,277,last_key if t-last_time<.65 else '--',23,gold,mono)
    for l,s in enumerate(log[-8:]):
        tx(958,396+l*30,s,20,mint if s.startswith(('first_diff','GPAK','slot_','TAPE','menu_')) else white,mono,274)
    box(24,651,round(900*t/cap['length']),3,mint)
    if n%600==0: print("live",t,flush=True)
    emit()
def result(case):
    lines=(base/(case+'.txt')).read_text().splitlines()
    assert lines[-1]=='1/1 passed'
    return lines[-3:]
def test_screen(case,title,desc,footer):
    begin()
    head('自动测试   /   实际命令及标准输出摘录','04   /   QEMU TEST')
    tx(54,107,title,43,white,bold)
    tx(56,201,desc,25,dim,regular,1160)
    box(53,276,1174,300)
    tx(80,303,'$ make test CASE='+case,29,gold,mono)
    tx(80,365,result(case)[0],25,white,mono,1080)
    caption(footer)
    emit(1.6)
    tx(80,437,result(case)[1],27,mint,mono,1080)
    tx(80,502,result(case)[2],26,mint,mono)
    emit(3.4)
test_screen("SYNC","线程同步与通信","复现丢失更新，测试原子操作、互斥锁和 FIFO 信号量交接。","压力和音乐线程共用同一套内核调度机制。阻塞线程等到资源就绪才会继续执行。")
test_screen("FS-004","E3   只读内存文件系统","向同一内核提交损坏和截断的资源包。","挂载失败后仍可使用原有文件索引，避免损坏的数据替换有效资源。")
def trial(i):
    return sorted((base.parent/'results'/f'PRESENT-00{i}').glob('*.png'))
def shots(i):
    images=[]
    for path in trial(i):
        with Image.open(path) as m:
            if i==2 or m.getpixel((35,60))!=m.getpixel((35,260)):
                images.append(m.convert("RGB"))
    return images
a,b=shots(1),shots(2)
begin()
head('P3   /   显示完整性','05   /   PL111')
for i in range(2):
    x=40+610*i
    case=f'PRESENT-00{i+1}'
    tx(x,87,'$ make test CASE='+case,25,gold,mono)
    tx(x,550,result(case)[1],23,mint,mono)
tx(40,601,'同一测试分两次绘制，上下半屏间隔 40 tick。每组采样 100 张，下方数字为混合帧数量。',23,dim)
caption("左侧选取单缓冲中途画面，右侧为双缓冲完成帧。两组均从本次测试的 QMP 截图中选取。")
template=im.copy()
for i in range(4):
    use(template)
    for j,ims in enumerate((a,b)):
        im.paste(ims[len(ims)*i//4].resize((580,387),Image.Resampling.NEAREST),(40+610*j,134))
    emit(2.5)
test_screen('PACE-001','P3   定时睡眠与限帧','对比 60 Hz 忙等与定时休眠，检查非法帧率和一次 90 tick 停顿。','120 帧对照的详细记录见下一页。Idle 表示内核空闲线程获得的调度时间。')
begin()
head('P3   /   帧节奏实测','06   /   FRAME PACING')
txt=(base.parent/'results'/'PACE-001.log').read_text()
def values(s): return re.findall('^'+s+r'=(\d+)',txt,re.M)
tx(50,112,'相同限帧目标下的空闲时间',45,white,bold)
for j,name in enumerate(['忙等待','定时休眠']):
    y=255+164*j
    tx(53,y,name,31,white,bold)
    tx(250,y,'P99   '+values('p99_interval')[j]+' tick',28,dim,mono)
    idle=int(values('idle')[j])
    tx(957,y,f'Idle   {idle} tick',28,mint,mono)
    box(53,y+62,1150,24,panel)
    if idle: box(53,y+62,min(1150,int(1150*idle/2000)),24,mint)
caption("两组各执行 120 帧。定时睡眠让出 CPU，图中仅为该限帧测试的内核计数。")
emit(6)
test_screen('MENU-003','关机请求与退出确认','先取消一次，再确认退出。QEMU 收到虚拟开发板发出的关机请求。','脚本等待 QEMU 主动退出，并检查返回状态。完整测试入口为 make test。')
begin()
head('项目演示结束','07   /   GAMEOS')
tx(52,162,'GameOS',88,mint,bold)
tx(58,319,'ARM Cortex-A9    /    QEMU',33,white,bold)
tx(58,430,'构建与运行     make prepare     /     make all     /     make run CASE=LIVE',25,dim)
tx(58,490,'全部测试        make test',25,dim)
caption('演示中的 QMP 自动操作只用于录制和验证。正常启动后由玩家使用键盘控制。')
emit(5)
pipe.stdin.close()
if pipe.wait(): raise RuntimeError('encoding failed')
