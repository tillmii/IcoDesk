import test from 'node:test'
import assert from 'node:assert/strict'
import {createRenderer} from 'vue'
import {decodeFrame, turnDirection, unpackFrame, streamFrame, transition} from '../src/display.js'
import {useDisplay} from '../src/useDisplay.js'

test('live turns follow reported changes, including wraparound and two modules', () => {
  assert.equal(turnDirection(1,1,4),0)
  assert.equal(turnDirection(1,2,4),1)
  assert.equal(turnDirection(2,1,4),-1)
  assert.equal(turnDirection(3,0,4),1)
  assert.equal(turnDirection(0,3,4),-1)
  assert.equal(turnDirection(0,1,2,-1),-1)
  assert.equal(turnDirection(1,0,2),1)
})

function frame() {
  const data = new Uint8Array(10273)
  data.set([0,0,0,248,224,7,31,0])
  data[32] = 0x21
  data[10271] = 0x30
  data[10272] = 2
  return data
}

test('lossless runs, raw fallback and malformed packets', () => {
  const raw = frame()
  const pairs = []
  for (let i=0; i<raw.length;) {
    let end=i+1
    while (end<raw.length && raw[i]===raw[end] && end-i<255) end++
    pairs.push(end-i,raw[i])
    i=end
  }
  assert.deepEqual(new Uint8Array(unpackFrame(Uint8Array.from(pairs).buffer)),raw)
  assert.equal(unpackFrame(raw.buffer),raw.buffer)
  for (const invalid of [[0,2],[5],[2,1],pairs.concat(1,1)])
    assert.throws(()=>unpackFrame(Uint8Array.from(invalid).buffer))
})

test('delta packet restores bytes against the previous target',()=>{
  const prev = frame()
  const pairs=[2,255,1,7]
  for(let n=prev.length-1;n>0;n-=255)pairs.push(Math.min(255,n),0)
  const data=Uint8Array.from(pairs).buffer
  assert.throws(()=>streamFrame(data))
  const {raw,direction}=streamFrame(data,prev)
  assert.equal(direction,-1)
  assert.equal(prev[0],0)
  prev[0]=7
  assert.deepEqual(raw,prev)
})

test('slide and shell start and finish together in either direction',()=>{
  for(const d of [1,-1]){
    assert.deepEqual(transition(0,d),{offset:0,shell:1,done:false})
    assert.equal(transition(125,d).offset,96)
    assert.equal(transition(50,d).shell,d>0?25:7)
    assert.deepEqual(transition(250,d),{offset:128,shell:1,done:true})
  }
})

test('RGB565, packed pixel order, last pixel and module index', () => {
  const rgba = new Uint8ClampedArray(128*160*4)
  assert.equal(decodeFrame(frame().buffer, rgba), 2)
  assert.deepEqual([...rgba.slice(0,8)], [255,0,0,255,0,255,0,255])
  assert.deepEqual([...rgba.slice(-8)], [0,0,0,255,0,0,255,255])
  assert.throws(() => decodeFrame(frame().slice(1).buffer, rgba))
})

test('PIN, input, hidden tab, unchanged frame and exit', async () => {
  globalThis.document = new EventTarget()
  globalThis.ImageData = class { data = new Uint8ClampedArray(128*160*4) }
  const calls = []
  let token, design='', sent
  globalThis.sessionStorage = {
    setItem(_, value){token=value}, getItem(){return token}, removeItem(){token=null}
  }
  globalThis.fetch = async (url, options) => {
    sent = options.headers
    calls.push([url,options.body,options.headers['X-IcoDesk-Pin']])
    if (sent['X-IcoDesk-Pin'] !== '123456' && sent['X-IcoDesk-Session'] !== 'test-session')
      return new Response(null,{status:403})
    if (options.body || url.endsWith('abc')) return new Response(null,{status:204})
    return new Response(frame(), {headers:{'X-Frame-Id':'abc','X-IcoDesk-Session':'test-session'}})
  }
  let view
  const app = createRenderer({createComment:()=>({}),insert(){},remove(){}}).createApp({
    setup(){view=useDisplay(assert.fail,()=>design);return ()=>null}
  })
  app.mount({})
  try {
    await assert.rejects(view.start('000000'), /403/)
    assert.equal(view.live.value,false)
    await view.start('123456')
    assert.equal(view.index.value,2)
    view.canvas.value={getContext:()=>({putImageData(){}})}
    view.paint()
    assert.equal(view.index.value,2)
    await view.send('right')
    assert.deepEqual(calls.at(-1),['/api/display','right',undefined])
    assert.equal(sent['X-IcoDesk-Session'],'test-session')
    document.hidden=true
    document.dispatchEvent(new Event('visibilitychange'))
    await new Promise(resolve=>setTimeout(resolve,250))
    assert.equal(calls.length,3)
    document.hidden=false
    design='#000000#ffffff#123456#ff0000'
    document.dispatchEvent(new Event('visibilitychange'))
    await new Promise(resolve=>setImmediate(resolve))
    assert.equal(calls.at(-1)[0],'/api/display?since=abc')
    assert.equal(view.status.value,'')
    assert.equal(sent['X-IcoDesk-Colors'],design)
    design=''
    document.dispatchEvent(new Event('visibilitychange'))
    await new Promise(resolve=>setImmediate(resolve))
    assert.equal(sent['X-IcoDesk-Colors'],'reset')
    view.stop()
    await view.send('tap')
    assert.equal(calls.length,5)
    assert.equal(await view.start(),true)
    assert.equal(sent['X-IcoDesk-Session'],'test-session')
    view.lock()
    assert.equal(await view.start(),false)
    // Exercise the real transport switch without a physical display.
    let socket
    globalThis.location = {hostname:'icodesk.local'}
    globalThis.WebSocket = class {
      static OPEN=1
      readyState=1
      constructor(url){this.url=url;socket=this}
      send(data){this.sent=data}
      close(){this.readyState=3}
    }
    await view.start('123456')
    await new Promise(resolve=>setTimeout(resolve,10))
    assert.equal(socket.url,'ws://icodesk.local:81/api/stream')
    socket.onopen()
    assert.equal(socket.sent,'test-session')
    const updated=frame()
    updated[10272]=1
    socket.onmessage({data:Uint8Array.from([0,1,...updated]).buffer})
    assert.equal(socket.sent,'+')
    assert.equal(view.streaming.value,true)
    assert.equal(view.index.value,1)
    socket.onclose()
    await new Promise(resolve=>setImmediate(resolve))
    assert.equal(view.streaming.value,false)
    assert.equal(calls.at(-1)[0],'/api/display?since=')
    assert.equal(view.index.value,2)
    view.lock()
  } finally {app.unmount()}
})
