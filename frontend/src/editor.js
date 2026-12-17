import {validLayout} from './layout.js'
import {textBytes} from './bitmap.js'

export const types={text:'Text',number:'Zahl',line:'Linie',rect:'Rechteck',circle:'Kreis',progress:'Balken',ring:'Ring'}
export const variables={
  'time.binaryHour':'Stunde (binär)','time.binaryMinute':'Minute (binär)','time.binarySecond':'Sekunde (binär)',
  'time.wordHour':'Stunde in Worten','time.wordMinute':'Minuten in Worten','date.yearProgress':'Jahresfortschritt',
  'time.clock':'Uhrzeit','time.hour':'Stunde','time.minute':'Minute','time.second':'Sekunde',
  'date.formatted':'Datum','date.weekday':'Wochentag','date.dayProgress':'Tagesfortschritt',
  'system.freeHeap':'Freier RAM','system.uptime':'Laufzeit','wifi.connected':'WLAN verbunden','wifi.rssi':'WLAN-Signal',
  'weather.temperature':'Temperatur','weather.code':'Wettercode','weather.minimum':'Tiefstwert morgen','weather.maximum':'Höchstwert morgen'
}
export const clone=value=>JSON.parse(JSON.stringify(value))
export const bytes=d=>new TextEncoder().encode(JSON.stringify(d)).length
const clamp=(x,a,b)=>Math.max(a,Math.min(b,Math.round(x)))

const alignment=e=>e.align==='center'?0.5:e.align==='right'?1:0
// Rectangles have a fixed outset so resizing never moves the opposite edge.
export function borderOutset(e){
  const s=e.stroke||1
  if(e.type==='rect')return e.fill?0:(s-1)/2
  return Math.max((s-1)/2,s-Math.max(0,Math.floor((Math.min(e.width,e.height)-2)/2)))
}
export function elementBox(e){
  const {x,y,type}=e
  if(type==='ring'||type==='circle'){
    const r=e.radius+(type==='circle'&&e.fill?1:e.stroke||(type==='ring'?5:1))/2
    return {x:x+.5-r,y:y+.5-r,width:2*r,height:2*r}
  }
  if(type==='text'||type==='number'){
    const size=e.size||1,width=Math.max(1,textBytes(e.content).length)*6*size
    return {x:x-width*alignment(e),y,width,height:8*size}
  }
  if(type==='line'){
    const s=e.stroke||1
    return {x:Math.min(x,e.x2)-(s-1)/2,y:Math.min(y,e.y2)-(s-1)/2,width:Math.abs(x-e.x2)+s,height:Math.abs(y-e.y2)+s}
  }
  const pad=borderOutset(e)
  return {x:x-pad,y:y-pad,width:e.width+2*pad,height:e.height+2*pad}
}

export function resizeElement(e,handle,dx,dy,width,snap=false){
  const step=n=>snap?Math.round(n/8)*8:Math.round(n)
  if(e.type==='line'){
    const x=handle==='end'?'x2':'x',y=handle==='end'?'y2':'y'
    return {...e,[x]:clamp(step(e[x]+dx),0,127),[y]:clamp(step(e[y]+dy),0,159)}
  }
  const left=handle.includes('w'),top=handle.includes('n')
  const dw=left?-dx:dx,dh=top?-dy:dy
  // Keep concentric rings on their shared centre.
  if(e.type==='circle'||e.type==='ring')
    return {...e,radius:clamp(step(e.radius+(dw+dh)/2),1,64)}
  if(e.type==='text'||e.type==='number'){
    const old=e.size||1,w=width/old
    const size=clamp(old+(dw*w+dh*8)/(w*w+64),1,5)
    return {...e,size,x:clamp(e.x+(alignment(e)-Number(left))*w*(size-old),0,127),
      y:clamp(e.y+(top?8*(old-size):0),0,159)}
  }
  const w=clamp(step(e.width+dw),1,left?e.x+e.width:128-e.x)
  const h=clamp(step(e.height+dh),1,top?e.y+e.height:160-e.y)
  return {...e,width:w,height:h,x:left?e.x+e.width-w:e.x,y:top?e.y+e.height-h:e.y}
}

export function moveElement(e,x,y){
  const dx=e.type==='line'?e.x2-e.x:0,dy=e.type==='line'?e.y2-e.y:0
  const next={...e,x:clamp(x,Math.max(0,-dx),Math.min(127,127-dx)),y:clamp(y,Math.max(0,-dy),Math.min(159,159-dy))}
  if(e.type==='line')Object.assign(next,{x2:next.x+dx,y2:next.y+dy})
  return next
}
export function makeElement(type,x=64,y=80){
  const base={
    text:{value:'Text',size:2,align:'center'},number:{value:42,size:2,align:'center',decimals:0},
    line:{x2:64,y2:0},rect:{width:48,height:28},circle:{radius:18},
    progress:{width:80,height:8,value:60,max:100},ring:{radius:24,value:60,max:100}
  }[type]
  const w=base.width||base.x2||0,h=base.height||0
  const e={type,x:0,y:0,color:base.size?'foreground':'accent',...base}
  return moveElement(e,clamp(x-w/2,0,127-w),clamp(y-h/2-(base.size?8:0),0,159-h))
}
// Browser hit tests return the frontmost painted node first.
export function dragLayer(hits,selected){
  return hits.includes(selected)?selected:(hits[0]??-1)
}
export function reorderLayer(layers,from,to){
  if(from<0||to<0||to>=layers.length||from>=layers.length)return from
  const [moved]=layers.splice(from,1)
  layers.splice(to,0,moved)
  return to
}
export function blank(){
  return {engine:'layout-v1',id:'custom-'+crypto.getRandomValues(new Uint32Array(1))[0].toString(36),version:1,title:'Mein Modul',layout:[]}
}
export function fromInstance(c){
  const d=clone(c.definition)
  d.title=c.title
  for(const f of d.settings||[])f.default=c.values[f.key]
  return d
}
export function bindings(d){
  const result={...variables}
  for(const f of d.settings||[])result['settings.'+f.key]='Option · '+f.label
  for(const name of Object.keys(d.state||{}))result['state.'+name]='Zähler · '+name
  return result
}
export function problem(d){
  if(!d.layout.length)return 'Ziehe ein Element aufs Display oder tippe es an.'
  if(bytes(d)>8192)return 'Das Layout überschreitet 8 KiB.'
  if(!/^[!-~][ -~]{0,17}$/.test(d.title))return 'Titel mit 1–18 ASCII-Zeichen ohne führendes Leerzeichen eingeben.'
  const keys=bindings(d)
  const rows=[...d.layout,...Object.values(d.actions||{}).flat()]
  for(const [i,e] of rows.entries()){
    for(const k of ['value','max','visible','color']){
      const v=e[k]
      if(typeof v==='string'&&v.startsWith('{{')&&v.endsWith('}}')&&!Object.hasOwn(keys,v.slice(2,-2)))
        return 'Unbekannte Variable '+v+' in '+(i<d.layout.length?'Ebene '+(i+1):'einer Aktion')+'.'
    }
  }
  if(!validLayout(d))return 'Prüfe Zahlenbereiche, ASCII-Texte, Optionen und Aktionen.'
  return ''
}
export function history(initial){
  let current=JSON.stringify(initial),past=[],future=[]
  return {
    record(d){
      const next=JSON.stringify(d)
      if(next===current)return
      past.push(current)
      if(past.length>60)past.shift()
      current=next
      future=[]
    },
    step(redo=false){
      const from=redo?future:past,to=redo?past:future
      if(from.length){to.push(current);current=from.pop()}
      return JSON.parse(current)
    },
    get undo(){return !!past.length},
    get redo(){return !!future.length}
  }
}
