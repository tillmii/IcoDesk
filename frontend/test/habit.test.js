import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {parseCommunity} from '../src/community.js'
import {calendarDay,runEvent,syncDay,validLayout} from '../src/layout.js'
const list=parseCommunity(readFileSync(new URL('../../marketplace/community.json',import.meta.url),'utf8'))
const config=id=>list.find(p=>p.config.definition.id===id).config

test('habit icons follow the accent in opposite corners without a divider',()=>{
  const {layout}=config('habit').definition
  for(const x of [11,116]){
    assert(layout.some(e=>e.type==='circle'&&e.x===x&&e.y<30&&e.color==='accent'))
  }
  assert(!layout.some(e=>e.type==='line'&&e.y===e.y2))
  assert(layout.every(e=>!e.color.startsWith('#')))
  const counters=layout.filter(e=>['{{state.streak}}','{{state.best}}'].includes(e.value))
  assert.deepEqual(counters.map(e=>[e.x,e.y,e.size,e.align]),[[20,10,1,'left'],[107,10,1,'right']])
})

test('local days across DST, undo and missed days',()=>{
  const state={},c=config('habit')
  const tap=iso=>runEvent(c,state,'onClick','Berlin',Date.parse(iso))
  tap('2026-03-28T22:30Z')
  tap('2026-03-28T23:30Z')
  tap('2026-03-29T22:30Z')
  assert.deepEqual(state.vars,{done:1,streak:3,best:3})
  tap('2026-03-29T22:31Z')
  assert.deepEqual(state.vars,{done:0,streak:2,best:2})
  syncDay(c,state,calendarDay(Date.parse('2026-03-31T12:00Z'),'Berlin'))
  assert.deepEqual(state.vars,{done:0,streak:0,best:2})
  tap('2026-03-31T12:00Z')
  assert.deepEqual(state.vars,{done:1,streak:1,best:2})
})
test('pet taps restart the pulse instead of toggling it',()=>{
  const state={},c=config('pixel-pet')
  for(const now of [10000,11234]){
    runEvent(c,state,'onClick','UTC0',now)
    assert.equal(state.vars.happy,1)
    assert.equal(state.expires.happy,now+2000)
  }
})
test('invalid streak and pulse actions are rejected',()=>{
  const d=structuredClone(config('habit').definition)
  delete d.state.best
  assert.equal(validLayout(d),false)
  const pet=structuredClone(config('pixel-pet').definition)
  pet.actions.onClick[0].pulseMs=-1
  assert.equal(validLayout(pet),false)
})
