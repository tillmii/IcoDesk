import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {pack,unpack,upgrade,privateCopy,parseCommunity,fetchCommunity} from '../src/community.js'
import {createInstance,validInstance,extras} from '../src/marketplace.js'
import {trialEntry} from '../src/trial.js'
import {layouts} from '../src/layouts.js'
import {submit} from '../../scripts/community.mjs'
const raw=readFileSync(new URL('../../marketplace/community.json',import.meta.url),'utf8')
const list=parseCommunity(raw)
const meta={id:'someone/test',name:'Test',description:'My test',tags:[],category:'Gesundheit',license:'MIT',color:'#abcdef',version:'1.0.0',changes:'Initial'}
const doc=layouts[1].config.definition
test('community catalog and extra templates work offline and as trials',async()=>{
  for(const p of [...list,...extras]){
    assert(validInstance(trialEntry(p)))
    assert(validInstance(createInstance(p,[])))
  }
  const fetched=await fetchCommunity(async(url,opts)=>{
    assert(url.endsWith('/community.json'))
    assert.equal(opts.credentials,'omit')
    return new Response(raw)
  })
  assert.deepEqual(fetched.list,list)
  await assert.rejects(fetchCommunity(async()=>new Response(' '.repeat(262145))))
  await assert.rejects(fetchCommunity(async()=>new Response('',{status:404})))
})
test('packaging rejects invalid data, unsafe colors and unknown bindings',()=>{
  for(const patch of [{id:'../test'},{version:'1.02.0'},{color:'url(x)'},{tags:['a'.repeat(25)]}]){
    assert.throws(()=>pack({...meta,...patch},doc))
  }
  const bad=structuredClone(doc)
  bad.layout[0].value='{{system.unknown}}'
  assert.throws(()=>pack(meta,bad))
  const bundle=pack(meta,doc)
  assert.throws(()=>parseCommunity(JSON.stringify({schema:1,modules:[bundle,bundle]})))
  bundle.manifest.minFirmware='1.0.0'
  assert.equal(unpack(bundle).compatible,false)
})
test('upgrade plans preserve compatible values and never modify other copies',()=>{
  const p=unpack(pack({...meta,version:'1.9.0'},doc))
  const a=createInstance(p,[]),b=createInstance(p,[a])
  a.config.title='My water'
  a.config.values.amount=350
  const bundle=pack({...meta,version:'1.10.0'},doc)
  const next=upgrade(a,unpack(bundle))
  assert.equal(next.config.title,'My water')
  assert.equal(next.config.values.amount,350)
  assert.deepEqual(next.reset,[])
  assert.equal(b.config.definition.release,'1.9.0')
  bundle.layout.settings.find(f=>f.key==='amount').max=300
  assert.equal(upgrade(a,unpack(bundle)).reset.length,1)
  a.config.definition=privateCopy(a.config.definition)
  assert.equal(upgrade(a,unpack(bundle)),undefined)
})
test('issue review checks author and requires monotonically increasing releases',()=>{
  const issue={user:{login:'Someone'},body:'\n```json\n'+JSON.stringify(pack(meta,doc))+'\n```'}
  const before='{"schema":1,"modules":[]}'
  const after=submit(before,issue)
  assert.equal(parseCommunity(after).length,1)
  assert.throws(()=>submit(after,issue))
  assert.throws(()=>submit(before,{...issue,user:{login:'other'}}))
  assert.throws(()=>submit(before,{...issue,body:'invalid'}))
})
