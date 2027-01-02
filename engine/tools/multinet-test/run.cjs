// 用 S3 准备目录中的 C 模型描述符、发行 ZIP 和模拟 API 检查生命周期。
// 仅操作指定的临时目录，不会连接设备。Windows 在 VS x64 开发者终端运行。
const {execFileSync}=require('node:child_process');
const fs=require('node:fs'),p=require('node:path');
if(process.argv.length!==4)throw Error("用法：node run.cjs 已准备的有声构建目录 临时工作目录");
const prepared=p.resolve(process.argv[2]),base=p.resolve(process.argv[3]);
fs.mkdirSync(base,{recursive:true});
const cwd=fs.mkdtempSync(p.join(base,'mn-host-'));
const run=(cmd,args)=>execFileSync(cmd,args,{cwd,stdio:'inherit'});
const include=[__dirname,p.resolve(__dirname,'../../plugins/asr'),p.join(prepared,'voicewake')];
const adapter=p.join(prepared,'src/voicewake_model.c');
const check=p.join(__dirname,'smoke.cpp');
const zip=p.resolve(__dirname,'../../../packages/models/mn5q8-cn.zip');
if(process.platform==='win32'){
 const flags=['/nologo','/utf-8',...include.map(f=>'/I'+f)];
 run('cl',[...flags,'/std:c11','/FIms.h','/c',adapter]);
 run('cl',[...flags,'/std:c++17','/EHsc',check,'voicewake_model.obj','/Fe:smoke.exe']);
 run(p.join(cwd,'smoke.exe'),[zip]);
}else{
 const flags=include.map(f=>'-I'+f);
 run('cc',[...flags,'-std=c11','-c',adapter]);
 run('c++',[...flags,'-std=c++17',check,'voicewake_model.o','-o','smoke']);
 run(p.join(cwd,'smoke'),[zip]);
}

const engine=p.resolve(__dirname,'../..');
const source=fs.readFileSync(p.join(engine,'src/voicebox.h'),'utf8');
const begin=source.indexOf('static std::atomic<unsigned> fifoPeak');
const end=source.indexOf('// 一次唤醒只驻留一个命令模型',begin);
if(begin<0||end<begin)throw Error('未找到实际收音实现，请检查测试范围');
fs.writeFileSync(p.join(cwd,'capture-under-test.h'),source.slice(begin,end));
function test(name,file,params=[]){
 const win=process.platform==='win32',exe=p.join(cwd,name+(win?'.exe':''));
 if(win)run('cl',['/nologo','/utf-8','/std:c++17','/EHsc','/I'+cwd,file,'/Fe:'+exe]);
 else run('c++',['-std=c++17','-pthread','-I'+cwd,file,'-o',exe]);
 run(exe,params);
}
test('capture',p.join(__dirname,'capture.cpp'));
test('words',p.join(engine,'tests/asrwords.cpp'),[p.join(engine,'config/voice-commands.txt'),p.join(engine,'plugins/tts/zh.bin')]);
test('echo',p.join(engine,'tests/voiceecho.cpp'));
