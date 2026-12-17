import test from 'node:test'
import assert from 'node:assert/strict'
import {editPin} from '../src/pin.js'
import {readBackup} from '../src/backup.js'
import defaults from '../src/config.json' with {type:'json'}
import catalog from '../src/catalog.json' with {type:'json'}

test('advances through all six positions and submits once with a leading zero',()=>{
  let digits=Array(6).fill(''),focus=0
  const completed=[]
  for(const [i,n] of [...'012345'].entries()){
    assert.equal(focus,i)
    const result=editPin(digits,focus,n)
    digits=result.digits
    focus=result.focus
    if(result.code)completed.push(result.code)
  }
  assert.deepEqual(completed,['012345'])
})
test('paste, deletion, gaps and replacement',()=>{
  const all=editPin(Array(6).fill(''),3,'012 345')
  assert.equal(all.code,'012345')
  const gap=editPin(all.digits,2,'')
  assert.equal(gap.code,'')
  assert.equal(gap.focus,2)
  assert.equal(editPin(gap.digits,2,'x').code,'')
  assert.equal(editPin(gap.digits,2,'7').code,'017345')
  assert.equal(editPin(gap.digits,5,'5').focus,2)
})
test('WLAN can be hidden but the start module must remain enabled',async()=>{
  const config=structuredClone(defaults)
  assert.equal(catalog.find(d=>d.id==='WiFi').required,false)
  config.modules.find(m=>m.name==='WiFi').enabled=false
  const restore=()=>readBackup(new Blob([JSON.stringify(config)]),catalog,defaults)
  assert.deepEqual((await restore()).modules,config.modules)
  config.startModule='WiFi'
  await assert.rejects(restore())
})
