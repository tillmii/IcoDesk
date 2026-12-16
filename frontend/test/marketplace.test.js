import test from 'node:test'
import assert from 'node:assert/strict'
import defaults from '../src/config.json' with {type:'json'}
import catalog from '../src/catalog.json' with {type:'json'}
import {packages,createInstance,validInstance,limit} from '../src/marketplace.js'
import {readBackup} from '../src/backup.js'

const restore=modules=>readBackup(new Blob([JSON.stringify({...defaults,startModule:modules[0].name,modules:[...defaults.modules,...modules]})]),catalog,defaults)

test('all eight packages round trip, with the first as startup',async()=>{
  const modules=packages.map(p=>createInstance(p,[]))
  assert.equal(modules.length,limit)
  assert.equal(createInstance(packages[0],modules),undefined)
  assert.deepEqual((await restore(modules)).modules.slice(-limit),modules)
  await assert.rejects(restore([...modules,createInstance(packages[0],[])]))
})
test('legacy timers can coexist with independent copies',async()=>{
  const legacy={name:'Community',enabled:true,config:packages[0].config}
  const a=createInstance(packages[0],[legacy]),b=createInstance(packages[0],[legacy,a])
  assert.notEqual(a.name,b.name)
  assert.notEqual(a.config.title,b.config.title)
  a.config.phases[0].seconds=42
  assert.equal(b.config.phases[0].seconds,1500)
  assert.equal((await restore([legacy,b,a])).startModule,'Community')
  await assert.rejects(restore([a,a]))
  await assert.rejects(restore([legacy,legacy]))
  await assert.rejects(restore([{...a,enabled:false}]))
})
test('reject invalid dates, unknown engines and mismatched package ids',()=>{
  const m=createInstance(packages.find(p=>p.id==='countdown'),[])
  m.config.date='2027-02-29'
  assert.equal(validInstance(m),false)
  m.config.date='2028-02-29'
  assert.equal(validInstance(m),true)
  assert.equal(validInstance({...m,moduleId:'coffee'}),false)
  m.config.engine='script'
  assert.equal(validInstance(m),false)
})
