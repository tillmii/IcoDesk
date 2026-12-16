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
  const legacy={...config}
  delete legacy.body
  delete legacy.ring
  assert.equal(deviceModel(await read(legacy),phone).body,phone.body)
  await assert.rejects(read({...legacy,ring:'#abcdef'}),/Gehäuse/)
  await assert.rejects(read({...legacy,...pc,body:'invalid'}),/Gehäuse/)
})
