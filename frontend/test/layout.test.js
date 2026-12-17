import test from 'node:test'
import assert from 'node:assert/strict'
import {layouts} from '../src/layouts.js'
import {compactLayouts,expandLayouts,layoutPackage,runEvent,resolve,validLayout} from '../src/layout.js'
import {createInstance,validInstance} from '../src/marketplace.js'
import {trialEntry} from '../src/trial.js'
import {readBackup} from '../src/backup.js'
import defaults from '../src/config.json' with {type:'json'}
import catalog from '../src/catalog.json' with {type:'json'}
import {canPersist,setPersistent} from '../src/layout.js'

test('persistence is optional and excludes pulses and unknown or repeated keys',()=>{
  const d=structuredClone(layouts.find(p=>p.config.definition.id==='counter').config.definition)
  assert.equal(d.persist,undefined)
  setPersistent(d,'count',true)
  assert.deepEqual(d.persist,['count'])
  assert(validLayout(d))
  assert.deepEqual(trialEntry(layoutPackage(d)).config.definition.persist,['count'])
  for(const persist of [null,'count',['count','count'],['missing'],[3]])assert(!validLayout({...d,persist}))
  d.actions.onClick=[{type:'set',target:'count',value:1,pulseMs:500}]
  assert(!canPersist(d,'count'))
  assert(!validLayout(d))
  setPersistent(d,'count',false)
  assert(!('persist'in d))
  assert(validLayout(d))
})

test('one copy of each layout survives save, reload, portable backup and trial',async()=>{
  const modules=layouts.map(p=>createInstance(p,[]))
  modules.push(createInstance(layouts[1],modules))
  modules.at(-1).config.values.amount=350
  for(const p of layouts)assert(validInstance(trialEntry(p)))
  const original={...defaults,modules:[...defaults.modules,...modules],startModule:modules[0].name}
  const files=new Map()
  const wire=await compactLayouts(original,{},async(url,{body})=>{
    const key=String(files.size).padStart(32,'0')
    files.set(key,JSON.parse(body))
    return Response.json({key})
  })
  assert.equal(files.size,6)
  assert.equal(wire.modules.at(-1).config.definition,undefined)
  await expandLayouts(wire,async url=>Response.json(files.get(url.split('=')[1])))
  assert.deepEqual(wire,original)
  const restored=await readBackup(new Blob([JSON.stringify(wire)]),catalog,defaults)
  assert.deepEqual(restored.modules,original.modules)
})
test('independent counters, configured actions, reset and rollover',()=>{
  const c=createInstance(layouts[1],[]).config,a={},b={}
  c.values.amount=350
  runEvent(c,a,'onClick')
  runEvent(c,a,'onClick')
  assert.equal(resolve('{{state.consumed}}',c,a,{}),700)
  assert.equal(resolve('{{state.consumed}}',c,b,{}),0)
  runEvent(c,a,'onNewDay')
  assert.equal(a.vars.consumed,0)
  for(const [type,expected] of [['set',4],['decrement',0],['toggle',1],['reset',0]]){
    c.definition.actions.onClick=[{type,target:'consumed',value:4}]
    runEvent(c,a,'onClick')
    assert.equal(a.vars.consumed,expected)
  }
})
test('reject invalid actions, invalid fields, unknown elements and oversized layouts',()=>{
  const d=layouts[1].config.definition
  for(const patch of [{actions:{onClick:[{type:'eval',target:'consumed'}]}},
    {state:{}},{settings:Array(13).fill(d.settings[0])},{layout:Array(33).fill(d.layout[0])},
    {layout:[{type:'html',x:0,y:0}]},{title:'A'.repeat(8192)},{actions:{onClick:[{type:'reset',target:'constructor'}]}}]){
    assert.throws(()=>layoutPackage({...d,...patch}))
  }
  assert(!validLayout(d,{goal:500,amount:0}))
})
test('generated field types validate against settings',()=>{
  const d={...layouts[0].config.definition,settings:[
    {type:'select',key:'choice',options:['x','y'],default:'x'},
    {type:'date',key:'day',default:'2028-02-29'},
    {type:'time',key:'start',default:'12:00'}
  ].map(f=>({...f,label:f.key}))}
  const c=layoutPackage(d).config
  assert(validLayout(d,c.values))
  assert(!validLayout(d,{...c.values,day:'2027-02-29'}))
  assert(!validLayout(d,{...c.values,start:'25:00'}))
  assert(!validLayout(d,{...c.values,choice:'bad'}))
})
