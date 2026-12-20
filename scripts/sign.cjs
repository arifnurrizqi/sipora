const fs=require('node:fs'), crypto=require('node:crypto');
const keyFile='.sipora-private/ota.pem', header='include/OtaPublicKey.h';
const version=fs.readFileSync('include/Version.h','utf8').match(/SIPORA_VERSION "([0-9.]+)"/)[1];
if(!fs.existsSync(keyFile)){
  if(fs.existsSync(header)) throw Error('Pulihkan kunci OTA asli sebelum build.');
  fs.mkdirSync('.sipora-private',{recursive:true});
  const keys=crypto.generateKeyPairSync('ec',{namedCurve:'prime256v1'});
  fs.writeFileSync(keyFile,keys.privateKey.export({type:'pkcs8',format:'pem'}),{flag:'wx',mode:0o600});
}
const key=fs.readFileSync(keyFile);
const pub=crypto.createPublicKey(key).export({format:'der',type:'spki'});
const source='#pragma once\nstatic const unsigned char otaKey[] = {' + [...pub].join(',') + '};\n';
if(!fs.existsSync(header)) fs.writeFileSync(header,source);
if(fs.readFileSync(header,'utf8').replaceAll('\r','')!==source)throw Error('Kunci OTA berbeda.');
if(process.argv[2]==='sign'){
  const app=fs.readFileSync(process.argv[3]);
  if(app[0]!==0xe9||app.readUInt16LE(12)!==5||app.length>0x140000)throw Error('Image ESP32-C3 tidak valid');
  const descriptor=Buffer.alloc(96);
  descriptor.write('SIPORA-C3-V1');
  descriptor.writeUInt32LE(app.length,12);
  const signature=crypto.sign('sha256',app,key);
  descriptor[16]=signature.length;
  signature.copy(descriptor,17);
  fs.mkdirSync('firmware',{recursive:true});
  const dest='firmware/SIPORA_v'+version+'.bin';
  fs.writeFileSync(dest,Buffer.concat([descriptor,app]));
  console.log('Paket OTA '+dest);
}
