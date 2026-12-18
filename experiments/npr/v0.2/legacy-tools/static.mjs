// 静态兼容性验证：不需要 WebGL，直接检查共享配置与原型接入。
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import {fileURLToPath} from 'node:url';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const source = process.env.FATE_SOURCE || path.dirname(root);
// 在独立 JS 环境运行共享核心，避免依赖浏览器渲染。
const ctx = {window:{}, structuredClone};
vm.runInNewContext(fs.readFileSync(path.join(root,'core/npr-core.js'),'utf8'),ctx);
const core=ctx.window.FateNPR, results=[];
function test(name,fn){try{fn();results.push({name,status:'pass'});}catch(e){results.push({name,status:'fail',error:String(e)});}}
const fixtures=[['Fate-NPR-3-Styles.html','look'],['Fate-NPR-Shot-Lab.html','shot'],['Fate-Shot-Track-Editor.html','shot'],['Fate-Observatory-Scene.html','observatory']];
for(const [file,variant] of fixtures){
 const original=fs.readFileSync(path.join(source,file),'utf8'), migrated=fs.readFileSync(path.join(root,file),'utf8');
 // 比较原始配置全部字段，不仅仅比较选取的几个数值。
 test(file+' 三套风格原始参数一致',()=>{
  const raw=original.match(/var [\w$]+=(\{classic:\{.*?\}\});/)[1];
  const expected=vm.runInNewContext('('+raw+')');
  const actual=core.profiles();
  for(const id of Object.keys(expected)){
   for(const [key,value] of Object.entries(expected[id]))assert.equal(JSON.stringify(actual[id][key]),JSON.stringify(value),id+'.'+key);
  }
 });
 test(file+' GLSL 原文一致',()=>assert.equal(core.surface[variant],original.match(/var \w+=`(\nuniform vec3 nprKey,.*?\n)`;/s)[1]));
 test(file+' 共享模型数据一致',()=>assert.equal(fs.readFileSync(path.join(root,'core/model.js'),'utf8').match(/window.NPR_MODEL="([A-Za-z0-9+/=]+)"/)[1],original.match(/window.NPR_MODEL="([A-Za-z0-9+/=]+)"/)[1]));
 test(file+' 共享接入与配置策略',()=>{for(const token of ['core/model.js','core/npr-core.js','window.FateNPR.profiles()','window.FateNPR.surface.'+variant,'nprMode.value=s.mode','window.FateNPR.outlineVisible(s,n)','window.FateNPR.classifyVRoid(s)'])assert.ok(migrated.includes(token),token);});
}
test('配置隔离',()=>{const a=core.profiles();a.classic.cut[0]=0;assert.equal(core.profiles().classic.cut[0],0.53);});
test('原有反壳规则',()=>{const p=core.profiles();for(const role of ['face','hair','cloth','eye','accent','line']){assert.equal(core.outlineVisible(p.classic,role),true);assert.equal(core.outlineVisible(p.bishoujo,role),role==='hair');assert.equal(core.outlineVisible(p.volume,role),false);}});
test('第四风格只扩展配置',()=>{const p=core.profiles();assert.equal(p.dusk.mode,p.classic.mode);assert.notEqual(p.dusk.shade,p.classic.shade);assert.equal(p.dusk.bands,p.classic.bands);assert.ok(core.outlineVisible(p.dusk,'hair'));assert.ok(fs.readFileSync(path.join(root,fixtures[0][0]),'utf8').includes('data-profile="dusk"'));});
test('VRoid 命名回退分类',()=>{for(const [name,role] of [['EyeIris','eye'],['Eyelash','line'],['M_HAIR','hair'],['Face_00_SKIN','face'],['Accessory','accent'],['Other','cloth']])assert.equal(core.classifyVRoid(name),role);});
fs.writeFileSync(path.join(root,'evidence/static.json'),JSON.stringify(results,null,2));
for(const r of results)console.log(r.status,r.name,r.error||'');
if(results.some(r=>r.status==='fail'))process.exitCode=1;
