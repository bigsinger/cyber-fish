// 固定顺序、时间与对齐。ZIP 本身就能原样保存和映射，板端不解压模型。
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const read=f=>fs.readFileSync(f);
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
if(process.argv.length!==4)throw Error('用法：node mn5-pack.cjs 输入二进制文件 输出ZIP');
const data=read(process.argv[2]);
if(sha(data)!=='ee9c814ae15848ed5f1738e186674b88063319c669e8187210c0b9c584dffcf5')throw Error('需要 ESP-SR v1.9.5 的 mn5q8_cn 三段原始数据');
const u16=n=>{const b=Buffer.alloc(2);b.writeUInt16LE(n);return b};
const u32=n=>{const b=Buffer.alloc(4);b.writeUInt32LE(n>>>0);return b};
function crc(bin){let a=-1;for(const x of bin){a^=x;for(let i=0;i<8;i++)a=(a>>>1)^((a&1)?0xedb88320:0)}return ~a}
let pos=0;const blocks=[],directory=[];
function entry(file,bytes){
 const name=Buffer.from(file),meta=Buffer.concat([u16(20),u16(0),u16(0),u16(0),u16(0x5c21),u32(crc(bytes)),u32(bytes.length),u32(bytes.length),u16(name.length),u16(0)]);
 const head=Buffer.concat([u32(0x04034b50),meta,name]);
 blocks.push(head,bytes);
 directory.push(Buffer.concat([u32(0x02014b50),u16(20),meta,u16(0),u16(0),u16(0),u32(32),u32(pos),name]));
 pos+=head.length+bytes.length;
}
entry('mn5q8-zh.model.bin',data);
if(blocks[0].length!==48)throw Error('未对齐');
entry('LICENSE-ESP-SR.txt',read(path.join(__dirname,'../third_party/wakenet9/LICENSE')));
entry('README.txt',Buffer.from('乐鑫 ESP-SR v1.9.5 · MultiNet 5 Q8 中文 · 仅用于乐鑫芯片\nhttps://github.com/espressif/esp-sr/tree/v1.9.5/model/multinet_model/mn5q8_cn\n顺序为 _MODEL_INFO_、mn5q8_index、mn5q8_data。不要解压或修改，上传整个 ZIP。\n'));
const central=Buffer.concat(directory);
const zip=Buffer.concat([...blocks,central,u32(0x06054b50),u32(0),u16(3),u16(3),u32(central.length),u32(pos),u16(0)]);
if(zip.length>0x220000)throw Error('模型过大');
fs.mkdirSync(path.dirname(path.resolve(process.argv[3])),{recursive:true});
fs.writeFileSync(process.argv[3],zip);
console.log(zip.length,sha(zip));
