// 仅调用原生工具链，输出独立提供者镜像。由现有发行流程签名。
const {execFileSync}=require('node:child_process'), fs=require('node:fs'), path=require('node:path');
const prefix=path.join(process.env.PLATFORMIO_CORE_DIR||path.join(require('node:os').homedir(),'.platformio'),'packages','toolchain-xtensa-esp32s3','bin','xtensa-esp32s3-elf-');
const out=path.resolve(process.argv[2]),elf=out+'.elf';
fs.mkdirSync(path.dirname(out),{recursive:true});
const run=(name,args)=>execFileSync(prefix+name,args,{cwd:__dirname,stdio:'inherit'});
run('gcc',['-std=c11','-O3','-ffast-math','-mlongcalls','-mtext-section-literals','-fno-builtin','-ffunction-sections','-fno-jump-tables','-nostdlib','-Wl,-T,provider.ld','-o',elf,'lvdou.c','data.S','-lgcc']);
run('objcopy',['-O','binary','-j','.header','-j','.text','-j','.rodata',elf,out]);
const bin=fs.readFileSync(out), entry=bin.readUInt32LE(16);
if(bin.readUInt32LE(0)!==0x31535454||entry<0x42700040||entry>=0x42700000+bin.length||bin.length>0x40000)throw Error('语音包入口或大小错误');
console.log('TTS1',bin.length,entry.toString(16));
