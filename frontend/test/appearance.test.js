import {webTheme,contrast} from '../src/webTheme.js'
import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {readBackup} from '../src/backup.js'
import {defaultCase,deviceModel,syncCase} from '../src/appearance.js'

const load=name=>JSON.parse(readFileSync(new URL('../src/'+name+'.json',import.meta.url)))
const config=load('config'),catalog=load('catalog')
const pc={body:'#001122',ring:'#c0a3ff'}
const phone={body:'#ffffff',ring:'#abcdef'}

test('only use browser colors until colors have been saved to the device',()=>{
  assert.deepEqual(deviceModel({},null),defaultCase)
  assert.deepEqual(deviceModel({},pc),pc)
  assert.deepEqual(deviceModel(pc,phone),pc)
  assert.deepEqual(deviceModel({},{body:'invalid'}),defaultCase)
})
test('another tab receives saved colors without losing its own edits',()=>{
  const saved={...pc},model={...pc,ring:'#123456'}
  syncCase(model,saved,phone)
  assert.deepEqual(model,{body:phone.body,ring:'#123456'})
  assert.deepEqual(saved,phone)
})
test('color backup round trip and compatibility with older files',async()=>{
  const read=data=>readBackup(new Blob([JSON.stringify(data)]),catalog,config)
  const restored=await read({...config,...pc})
  assert.equal(restored.body,pc.body)
  assert.equal(restored.ring,pc.ring)
  assert.equal((await read({...config,adaptWeb:false})).adaptWeb,false)
  await assert.rejects(read({...config,adaptWeb:0}))
  const legacy={...config}
  delete legacy.body
  delete legacy.ring
  assert.equal(deviceModel(await read(legacy),phone).body,phone.body)
  await assert.rejects(read({...legacy,ring:'#abcdef'}),/Gehäuse/)
  await assert.rejects(read({...legacy,...pc,body:'invalid'}),/Gehäuse/)
})

test('web colors are optional and synchronized independently of local changes',()=>{
  const saved={...pc},model={...pc}
  assert.ok(webTheme({...model,colors:config.colors})['--page'])
  syncCase(model,saved,{...phone,adaptWeb:false})
  assert.deepEqual(webTheme(model),{})
  model.adaptWeb=true
  syncCase(model,saved,{...pc,adaptWeb:false})
  assert.equal(model.adaptWeb,true)
  assert.equal(saved.adaptWeb,false)
})

test('accent labels, primary actions and secondary text retain contrast',()=>{
  for(let i=0;i<4096;i++){
    const accent='#'+i.toString(16).padStart(3,'0').replace(/./g,'$&$&')
    const theme=webTheme({...phone,colors:{accent}})
    for(const bg of ['--active','--selected','--panel','--card']){
      assert.ok(contrast(theme['--mint'],theme[bg])>=4.5,accent)
    }
    for(const bg of ['--selected','--card','--page']){
      assert.ok(contrast('#a4aab4',theme[bg])>=4.5,accent)
    }
    assert.ok(contrast(theme['--mint'],theme['--on-accent'])>=4.5,accent)
  }
})
