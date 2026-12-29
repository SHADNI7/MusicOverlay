'use strict';
const cp = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const MAX=1024*1024;
function dpapi(input, decrypt){
  if(process.platform!=='win32')throw new Error('Защищённое хранилище доступно только в Windows.');
  const b=Buffer.isBuffer(input)?input:Buffer.from(input,'utf8');
  if(b.length>MAX)throw new Error('Превышен размер защищённых данных.');
  const operation=decrypt?'Unprotect':'Protect';
  // Fixed code; credentials are exchanged only over stdin/stdout, never process arguments.
  const script=`$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.Security; $v=[Convert]::FromBase64String([Console]::In.ReadToEnd()); $o=[Security.Cryptography.ProtectedData]::${operation}($v,$null,[Security.Cryptography.DataProtectionScope]::CurrentUser); [Console]::Out.Write([Convert]::ToBase64String($o))`;
  const executable=path.join(process.env.SystemRoot||'C:\\Windows','System32','WindowsPowerShell','v1.0','powershell.exe');
  const r=cp.spawnSync(executable,['-NoLogo','-NoProfile','-NonInteractive','-Command',script],{input:b.toString('base64'),encoding:'utf8',windowsHide:true,timeout:15000,maxBuffer:2*MAX});
  if(r.error||r.status!==0||!/^[A-Za-z0-9+/]+={0,2}$/.test(r.stdout||''))throw new Error('Не удалось обратиться к защищённому хранилищу Windows.');
  const o=Buffer.from(r.stdout,'base64');if(!o.length||o.length>MAX)throw new Error('Некорректный результат защищённого хранилища.');return o;
}
function protect(input){return dpapi(input,false);}
function unprotect(input){return dpapi(input,true);}
function atomicBytes(file,bytes){
  const dir=path.dirname(file);fs.mkdirSync(dir,{recursive:true,mode:0o700});
  const tmp=path.join(dir,`.tmp-${crypto.randomBytes(12).toString('hex')}`);
  let fd;
  try{fd=fs.openSync(tmp,'wx',0o600);fs.writeFileSync(fd,bytes);fs.fsyncSync(fd);fs.closeSync(fd);fd=undefined;fs.renameSync(tmp,file);}finally{if(fd!==undefined)fs.closeSync(fd);try{fs.unlinkSync(tmp);}catch(e){if(e.code!=='ENOENT')throw e;}}
}
function sealFile(file,obj){const plain=Buffer.from(JSON.stringify(obj),'utf8');try{atomicBytes(file,protect(plain));}finally{plain.fill(0);}}
function openFile(file){if(!fs.existsSync(file))return null;const info=fs.lstatSync(file);if(!info.isFile()||info.size>MAX)throw new Error('Недопустимый защищённый файл.');const b=unprotect(fs.readFileSync(file));try{return JSON.parse(b.toString('utf8'));}finally{b.fill(0);}}
module.exports={protect,unprotect,sealFile,openFile,atomicBytes};
