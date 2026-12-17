import test from 'node:test'
import assert from 'node:assert/strict'
import {setTimeout as wait} from 'node:timers/promises'
import {prepare,raster,rgb565} from '../src/raster.js'
import {decodeFrame} from '../src/display.js'
import {layoutPackage} from '../src/layout.js'
import {trialEntry} from '../src/trial.js'
import {blank} from '../src/editor.js'

const colors={background:'#000000',foreground:'#ffffff',accent:'#00ffff',danger:'#ff0000'}
function render(layout,palette=colors){
  const c={definition:{layout}}
  const pixels=new Uint8ClampedArray(128*160*4)
  decodeFrame(raster(prepare(c,{}, {},palette),palette.background).buffer,pixels)
  return new Uint32Array(pixels.buffer)
}
function scene(stroke){
  return [
    {type:'line',x:0,y:0,x2:57,y2:29,color:'accent',stroke},
    {type:'line',x:112,y:30,x2:125,y2:0,stroke},
    {type:'circle',x:30,y:50,radius:17,stroke},
    {type:'circle',x:3,y:90,radius:13,fill:true,color:'danger'},
    {type:'circle',x:28,y:110,radius:1,stroke},
    {type:'ring',x:87,y:44,radius:24,value:83,max:100,stroke,color:'#3268ec'},
    {type:'rect',x:27,y:78,width:48,height:16,stroke},
    {type:'rect',x:119,y:102,width:40,height:6,fill:true},
    {type:'progress',x:105,y:78,width:8,height:42,vertical:true,value:3,max:7,stroke},
    {type:'progress',x:5,y:122,width:83,height:8,value:50,max:100,stroke},
    {type:'text',x:14,y:140,value:'ABC',align:'center',size:2},
    {type:'number',x:127,y:144,value:-42,decimals:1,size:2,align:'right',color:'accent'}
  ]
}
test('RGB565, clipping, transparent holes and layer order',()=>{
  assert.equal(rgb565('#ff0000'),0xf800)
  assert.equal(rgb565('#00ff00'),0x07e0)
  const p=render([{type:'rect',x:125,y:158,width:20,height:30,fill:true},
    {type:'circle',x:28,y:110,radius:1,stroke:9},
    {type:'circle',x:60,y:70,radius:10,stroke:3},
    {type:'rect',x:127,y:159,width:1,height:1,fill:true,color:'background'}])
  assert.ok(p.filter(v=>v!==p[0]).length>5)
  assert.equal(p[159*128+127],p[0])
  assert.equal(p[159*128],p[0])
  assert.notEqual(p[110*128+28],p[0])
  assert.equal(p[70*128+60],p[0])
  assert.notEqual(p[70*128+70],p[0])
})
test('all stroke widths preserve the bar midpoint and the circle opening closes at 3 px',()=>{
  for(const s of [1,3,5,7,9]){
    const p=render(scene(s)),background=p[159*128]
    assert.equal(p[110*128+28]===background,s===1)
    assert.notEqual(p[125*128+45],background)
    assert.equal(p[125*128+46],background)
    assert.notEqual(p[78*128+27],background)
    assert.equal(p[85*128+40],background)
  }
})
test('invalid editor values and hidden layers draw nothing',()=>{
  assert.deepEqual(render([{type:'circle',x:1,y:1,radius:1e12},{...scene(3)[0],visible:false}]),render([]))
})

// Opt in only with a local device and a free RAM preview slot.
test('compare every RGB565 pixel against the ESP32',{skip:!process.env.ICODESK_PIN},async()=>{
  const id=crypto.randomUUID().replaceAll('-','')
  async function api(path,body){
    const res=await fetch('http://icodesk.local/api/'+path,{method:body?'POST':'GET',
      redirect:'error',signal:AbortSignal.timeout(5000),body:body&&JSON.stringify({id,...body}),
      headers:{'X-IcoDesk-Pin':process.env.ICODESK_PIN,'Content-Type':'application/json'}})
    assert.ok(res.ok,path+' '+res.status)
    return res
  }
  const saved=await (await api('config')).json()
  const draft=blank()
  const actual=new Uint8ClampedArray(128*160*4)
  const differences=[]
  try{
    for(const stroke of [1,3,5,7,9]){
      draft.layout=scene(stroke)
      await api('trial',{action:stroke===1?'start':'change',entry:trialEntry(layoutPackage(draft))})
      await wait(850)
      const idx=decodeFrame(await (await api('display')).arrayBuffer(),actual)
      assert.equal(idx,saved.modules.filter(m=>m.enabled).length)
      const expected=render(draft.layout,saved.colors)
      const diff=new Uint32Array(actual.buffer).reduce((n,c,i)=>n+(c!==expected[i]),0)
      differences.push(diff)
    }
  }finally{await api('trial',{action:'stop'})}
  assert.deepEqual(await (await api('config')).json(),saved)
  assert.deepEqual(differences,[0,0,0,0,0])
})
