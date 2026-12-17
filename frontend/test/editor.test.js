import test from 'node:test'
import {dragLayer,elementBox,resizeElement} from '../src/editor.js'
import assert from 'node:assert/strict'
import {types,makeElement,moveElement,blank,fromInstance,bindings,history,problem,reorderLayer} from '../src/editor.js'
import {layoutPackage,runEvent} from '../src/layout.js'

test('all geometric elements accept only odd stroke widths up to nine',()=>{
  for(const type of ['line','circle','rect','ring','progress']){
    const e=makeElement(type,64,80),doc={...blank(),layout:[e]}
    for(let stroke=0;stroke<=11;stroke++){
      e.stroke=stroke
      assert.equal(!problem(doc),stroke%2===1&&stroke<=9)
      if(!problem(doc)&&['circle','ring'].includes(type))assert.equal(elementBox(e).width,2*e.radius+stroke)
    }
  }
})

test('selection follows both sides of the stroke and thin bars keep an opening',()=>{
  const rect={type:'rect',x:10,y:15,width:40,height:30,stroke:9}
  assert.deepEqual(elementBox(rect),{x:6,y:11,width:48,height:38})
  assert.deepEqual(elementBox({...rect,fill:true}),{x:10,y:15,width:40,height:30})
  const bar=elementBox({...rect,type:'progress',height:8})
  assert.equal(bar.height-18,2)
  assert.equal(bar.y+bar.height/2,19)
  assert.deepEqual(elementBox({type:'line',x:60,y:151,x2:120,y2:83,stroke:9}),
    {x:55.5,y:78.5,width:69,height:77})
})

test('shrinking thick rectangles keeps the opposite visible corner fixed',()=>{
  for(const stroke of [1,3,5,7,9]){
    const e={type:'rect',x:32,y:40,width:34,height:25,stroke}
    for(const key of ['nw','ne','sw','se']){
      const left=key.includes('w'),top=key.includes('n')
      const anchor=b=>[b.x+(left?b.width:0),b.y+(top?b.height:0)]
      const fixed=anchor(elementBox(e))
      for(let d=0;d<=36;d++){
        const box=elementBox(resizeElement(e,key,left?d:-d,top?d:-d))
        assert.deepEqual(anchor(box),fixed)
        assert.equal(box.width,Math.max(1,e.width-d)+stroke-1)
        assert.equal(box.height,Math.max(1,e.height-d)+stroke-1)
      }
    }
  }
})

test('ring handles track the outer stroke and preserve the common centre',()=>{
  const ring={type:'ring',x:64,y:80,radius:35}
  assert.deepEqual(elementBox(ring),{x:26.5,y:42.5,width:75,height:75})
  for(const key of ['nw','ne','sw','se']){
    assert.deepEqual(resizeElement(ring,key,key.includes('w')?-4:4,key.includes('n')?-4:4),{...ring,radius:39})
  }
  assert.equal(resizeElement(ring,'nw',200,200).radius,1)
  assert.equal(resizeElement(ring,'se',200,200).radius,64)
})

test('bitmap resizing uses whole scales and anchors the opposite corner',()=>{
  for(const type of ['text','number']){
    const e={type,x:64,y:80,align:'center',size:2,content:'05'}
    const {width}=elementBox(e)
    assert.equal(width,24)
    assert.deepEqual(resizeElement(e,'nw',-12,-8,width),{...e,size:3,x:58,y:72})
    for(let i=-110;i<110;i++){
      const {size}=resizeElement(e,'se',i,i,width)
      assert(Number.isInteger(size)&&size>=1&&size<=5)
    }
  }
})

test('shape resizing keeps the far edge and line endpoints independent',()=>{
  const bar={type:'progress',x:10,y:15,width:40,height:30}
  assert.deepEqual(resizeElement(bar,'nw',-100,10),{...bar,x:0,y:25,width:50,height:20})
  const line={type:'line',x:3,y:9,x2:20,y2:40}
  assert.deepEqual(resizeElement(line,'end',150,-80),{...line,x2:127,y2:0})
})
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
