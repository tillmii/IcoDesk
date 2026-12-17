import test from 'node:test'
import {dragLayer} from '../src/editor.js'
import assert from 'node:assert/strict'
import {types,makeElement,moveElement,blank,fromInstance,bindings,history,problem,reorderLayer} from '../src/editor.js'
import {layoutPackage,runEvent} from '../src/layout.js'
import {layouts} from '../src/layouts.js'
import {trialEntry} from '../src/trial.js'
import {createInstance,validInstance} from '../src/marketplace.js'

test('drag the selected hit or the frontmost layer and ignore empty space',()=>{
  assert.equal(dragLayer([5,4,0],0),0)
  assert.equal(dragLayer([5,4,0],1),5)
  assert.equal(dragLayer([5,4,0],-1),5)
  assert.equal(dragLayer([],2),-1)
})
test('all seven tools create valid layouts at each edge and in the center',()=>{
  const d=blank()
  assert(problem(d))
  for(const type of Object.keys(types)){
    for(const [x,y] of [[0,0],[64,80],[127,159]]){
      d.layout.push(makeElement(type,x,y))
      assert.equal(problem(d),'')
      assert(validInstance(trialEntry(layoutPackage(d))))
    }
  }
  assert(validInstance(createInstance(layoutPackage(d),[])))
})
test('dragging translates both line ends and constrains reversed lines',()=>{
  const line={type:'line',x:84,y:55,x2:4,y2:83}
  assert.deepEqual(moveElement(line,-20,200),{type:'line',x:80,y:131,x2:0,y2:159})
  assert.deepEqual(moveElement(line,130,-1),{type:'line',x:127,y:0,x2:47,y2:28})
  assert.equal(moveElement(makeElement('circle'),22.8,38).x,23)
})
test('layer ordering and undo/redo restore independent snapshots',()=>{
  const d=blank()
  d.layout=[makeElement('circle'),makeElement('rect')]
  const stack=history(d)
  assert.equal(reorderLayer(d.layout,0,1),1)
  assert.equal(d.layout[0].type,'rect')
  assert.equal(reorderLayer(d.layout,1,2),1)
  stack.record(d)
  stack.record(d)
  assert.equal(stack.step().layout[0].type,'circle')
  assert(!stack.undo)
  assert.equal(stack.step(true).layout[0].type,'rect')
  const copy=stack.step()
  copy.layout.pop()
  stack.record(copy)
  assert(!stack.redo)
})
test('copies adopt instance settings without changing originals or sharing state',()=>{
  for(const p of layouts)assert.equal(problem(fromInstance(p.config)),'')
  const original=createInstance(layouts[1],[])
  original.config.values.amount=400
  const d=fromInstance(original.config)
  const c=layoutPackage(d).config,state={}
  runEvent(c,state,'onClick')
  assert.equal(state.vars.consumed,400)
  d.settings[1].default=500
  assert.equal(original.config.values.amount,400)
  assert(bindings(d)['state.consumed'])
  d.layout[0].value='{{settings.missing}}'
  assert.match(problem(d),/missing/)
  assert(validInstance(original))
})
test('invalid layouts remain editable but cannot be installed or exported',()=>{
  const d=blank()
  d.layout=Array.from({length:33},()=>makeElement('text'))
  assert(problem(d))
  d.layout.pop()
  assert.equal(problem(d),'')
  d.author='a'.repeat(8192)
  assert.match(problem(d),/8 KiB/)
})
