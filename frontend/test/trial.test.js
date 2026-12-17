import test from 'node:test'
import assert from 'node:assert/strict'
import {trialEntry,trialSession} from '../src/trial.js'
import {packages,validInstance,createInstance,limit} from '../src/marketplace.js'
import {parseCatalog} from '../src/online.js'
import {readFileSync} from 'node:fs'

test('all previews are isolated and valid even with a full slot list',()=>{
  const online=parseCatalog(readFileSync(new URL('../../marketplace/catalog.json',import.meta.url),'utf8'))
  const occupied=packages.map(p=>createInstance(p,[]))
  for(const p of [...packages,...online]){
    const entry=trialEntry(p)
    assert(validInstance(entry))
    assert.equal(entry.name,'m-trial')
    entry.config.title='Test'
    assert.notEqual(p.config.title,'Test')
    assert.equal(createInstance(p,occupied),undefined)
  }
  assert.equal(occupied.length,limit)
})

test('coalesce edits and stop after the in-flight response',async()=>{
  const calls=[]
  let release
  const session=trialSession({},assert.fail,async(url,options)=>{
    calls.push(JSON.parse(options.body))
    if(calls.length===1)await new Promise(resolve=>release=resolve)
    return {ok:true}
  })
  const entry=trialEntry(packages[0])
  const ready=session.start(entry)
  session.change(entry)
  entry.config.title='Changed'
  session.change(entry)
  release()
  await ready
  session.stop()
  assert.deepEqual(calls.map(c=>c.action),['start','change','stop'])
  assert.equal(calls[1].entry.config.title,'Changed')
  assert.equal(new Set(calls.map(c=>c.id)).size,1)
  assert.match(calls[0].id,/^[a-f0-9]{32}$/)
})

test('closing during startup cancels queued edits',async()=>{
  const actions=[]
  const session=trialSession({},assert.fail,async(url,options)=>{
    actions.push(JSON.parse(options.body).action)
    return {ok:true}
  })
  const ready=session.start(trialEntry(packages[0]))
  session.change(trialEntry(packages[1]))
  session.stop()
  await ready
  assert.deepEqual(actions,['start','stop'])
})

test('a rejected position keeps the lease and clears the warning after the next edit',async()=>{
  const actions=[],messages=[]
  const session=trialSession({},assert.fail,async(url,options)=>{
    actions.push(JSON.parse(options.body).action)
    return actions.length===2?{ok:false,status:400}:{ok:true}
  },message=>messages.push(message))
  const entry=trialEntry(packages[0])
  try{
    await session.start(entry)
    for(let i=0;i<2;i++){
      session.change(entry)
      await new Promise(resolve=>setTimeout(resolve,300))
    }
  }finally{await session.stop()}
  assert.deepEqual(actions,['start','change','change','stop'])
  assert.match(messages[0],/abgelehnt/)
  assert.equal(messages[1],'')
})

test('rapid edits send just the last position after a pause',async()=>{
  const calls=[]
  const session=trialSession({},assert.fail,async(url,options)=>{
    calls.push(JSON.parse(options.body))
    return {ok:true}
  })
  const entry=trialEntry(packages[0])
  await session.start(entry)
  try{
    const wait=ms=>new Promise(resolve=>setTimeout(resolve,ms))
    for(let i=0;i<6;i++){
      entry.config.title=String(i)
      session.change(entry)
      await wait(35)
    }
    assert.equal(calls.length,1)
    await wait(240)
    assert.equal(calls.length,2)
    assert.equal(calls.at(-1).entry.config.title,'5')
  }finally{await session.stop()}
  assert.equal(calls.at(-1).action,'stop')
})

test('a transient connection loss retries a change without opening another slot',async()=>{
  const actions=[]
  const session=trialSession({},assert.fail,async(url,options)=>{
    actions.push(JSON.parse(options.body).action)
    if(actions.length===2)throw new TypeError('network')
    return {ok:true}
  })
  const entry=trialEntry(packages[0])
  try{
    await session.start(entry)
    session.change(entry)
    await new Promise(resolve=>setTimeout(resolve,300))
  }finally{await session.stop()}
  assert.deepEqual(actions,['start','change','change','stop'])
})
