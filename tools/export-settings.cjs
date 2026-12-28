// Optional one-time conversion. Never open the live LevelDB for writing.
const fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const {ClassicLevel}=require('../.native-sdk/profile-reader/node_modules/classic-level');
const allowed=new Set('settings layout session views cols columns labels collapsed pins favorites recent groups searches collections shortcuts hiddenButtons'.split(' '));
async function exportSettings(){
 const profile=path.join(process.env.LOCALAPPDATA,'com.zane.fileexplorer','EBWebView','Default','Local Storage','leveldb');
 const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'ZanesExplorer-profile-'));
 const groups=new Map();
 try{
  for(const name of fs.readdirSync(profile)){
   if(!/^(CURRENT|MANIFEST-\d+|\d+\.(log|ldb|sst))$/.test(name))continue;
   fs.copyFileSync(path.join(profile,name),path.join(tmp,name));
  }
  const db=new ClassicLevel(tmp,{createIfMissing:false,keyEncoding:'buffer',valueEncoding:'buffer'});
  await db.open();
  try{
   for await(const [key,data] of db.iterator()){
    const [origin,name]=key.toString('utf8').split('\0');
    if(!/^_(https?:\/\/tauri\.localhost|tauri:\/\/localhost|https?:\/\/localhost(:\d+)?)$/.test(origin)||!name)continue;
    const id=name.substring(1);
    if(!id.startsWith('vo.')||!allowed.has(id.slice(3)))continue;
    const record=groups.get(origin)||{};
    record[id.slice(3)]=JSON.parse(data.subarray(1).toString(data[0]===1?'latin1':'utf16le'));
    groups.set(origin,record);
   }
  }finally{await db.close();}
 }finally{fs.rmSync(tmp,{recursive:true,force:true});}
 const profileData=groups.get('_http://tauri.localhost')||groups.get('_https://tauri.localhost')||groups.values().next().value;
 if(!profileData)throw new Error('No explorer profile was found. No changes made.');
 const file=process.argv[2]||path.join(process.env.LOCALAPPDATA,'ZanesExplorer','legacy-profile.json');
 fs.mkdirSync(path.dirname(file),{recursive:true});
 fs.writeFileSync(file,JSON.stringify({schema:1,profile:profileData}),{flag:'wx'});
 for(const [k,v] of Object.entries(profileData))console.log(k,k==='settings'?v:Object.keys(v).length);
}
exportSettings().catch(e=>{console.error(e.message);process.exitCode=1;});
