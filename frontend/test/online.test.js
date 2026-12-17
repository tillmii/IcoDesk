import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {parseCatalog,fetchCatalog,canUpdate,updateInstance,phaseUpdate,source} from '../src/online.js'
import {createInstance,validInstance} from '../src/marketplace.js'
import {readBackup} from '../src/backup.js'
import defaults from '../src/config.json' with {type:'json'}
import catalog from '../src/catalog.json' with {type:'json'}

const raw=readFileSync(new URL('../../marketplace/catalog.json',import.meta.url),'utf8')
const list=parseCatalog(raw)
test('phase updates match repeated names in order and report removed phases',()=>{
  const timer=(...steps)=>({config:{phases:steps.map(([label,seconds])=>({label,seconds}))}})
  const old=timer(['A',15],['B',20],['A',30])
  const next=timer(['A',1],['C',2],['A',3])
  assert.deepEqual(phaseUpdate(old,next),{phases:timer(['A',15],['C',2],['A',30]).config.phases,reset:['B']})
  assert.equal(old.config.phases.length,3)
})
test('GitHub catalog loads without credentials or referrer',async()=>{
  assert.deepEqual(await fetchCatalog(async(url,options)=>{
    assert.equal(url,source)
    assert.equal(options.credentials,'omit')
    assert.equal(options.referrerPolicy,'no-referrer')
    return new Response(raw)
  }),list)
  await assert.rejects(fetchCatalog(async()=>new Response('',{status:404})))
  await assert.rejects(fetchCatalog(async()=>new Response(' '.repeat(65537))))
})
test('invalid packages and duplicate ids invalidate the response',()=>{
  const p=list[0]
  for(const patch of [{id:'pomodoro'},{id:'net-../'},{revision:0},{revision:65536},{color:'url(x)'},{config:{...p.config,engine:'script'}}])
    assert.throws(()=>parseCatalog(JSON.stringify({schema:1,modules:[{...p,...patch}]})))
  assert.throws(()=>parseCatalog(JSON.stringify({schema:1,modules:[p,p]})))
})
test('online instances survive offline backup and selective upgrades',async()=>{
  for(const p of list){
    const a=createInstance(p,[]),b=createInstance(p,[a])
    assert(validInstance(a))
    assert(!validInstance({...a,revision:-1}))
    const newer={...p,revision:p.revision+1}
    a.config.title='My timer'
    a.config.phases[0].seconds=42
    assert(canUpdate(a,newer))
    updateInstance(a,newer)
    assert(!canUpdate(a,p))
    assert.equal(a.config.title,'My timer')
    assert.equal(a.config.phases[0].seconds,42)
    assert.deepEqual(a.config.phases.slice(1),p.config.phases.slice(1))
    assert.equal(b.revision,p.revision)
    const data={...defaults,modules:[...defaults.modules,b,a],startModule:a.name}
    const restored=await readBackup(new Blob([JSON.stringify(data)]),catalog,defaults)
    assert.deepEqual(restored.modules.slice(-2),[b,a])
  }
})
