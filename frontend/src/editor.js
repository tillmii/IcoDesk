import {validLayout} from './layout.js'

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
