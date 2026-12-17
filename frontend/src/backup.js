import {dynamic,limit,validInstance} from './marketplace.js'
import {hasCase} from './appearance.js'
const record=v=>v!==null&&typeof v==='object'&&!Array.isArray(v)
const color=v=>typeof v==='string'&&/^#[a-f0-9]{6}$/i.test(v)
const text=(v,max)=>typeof v==='string'&&v.trim()&&!/[\x00-\x1f]/.test(v)&&new TextEncoder().encode(v).length<=max
const between=(v,min,max)=>Number.isFinite(v)&&v>=min&&v<=max

function validField(f,v){
  switch(f.type){
    case 'checkbox':return typeof v==='boolean'
    case 'number':return Number.isInteger(v)&&between(v,f.min,f.max)
    case 'color':return color(v)
    case 'location':return record(v)&&text(v.name,96)&&between(v.latitude,-90,90)&&between(v.longitude,-180,180)
    default:return false
  }
}

export async function readBackup(file,catalog,defaults){
  if(file.size>98304)throw Error('Die Datei ist größer als 96 KiB.')
  let data
  try{data=JSON.parse(await file.text())}
  catch{throw Error('Die Datei enthält kein lesbares JSON.')}
  if(!record(data)||data.version!==defaults.version)throw Error('Keine kompatible IcoDesk-Sicherung.')
  const {version,name,hostname,timezone,rotationSeconds,startModule,colors,modules}=data
  if(!text(name,32)||/[<>&"']/.test(name)||!text(hostname,31)||!/^[a-z0-9](?:[a-z0-9-]*[a-z0-9])?$/i.test(hostname)
    ||![defaults.timezone,'UTC0'].includes(timezone)||!Number.isInteger(rotationSeconds)||!between(rotationSeconds,0,86400))
    throw Error('Die Geräteeinstellungen sind ungültig.')
  if(!record(colors)||!Object.keys(defaults.colors).every(k=>color(colors[k])))throw Error('Ungültige Displayfarben.')
  if(!Array.isArray(modules)||!modules.length)throw Error('Die Modulliste fehlt.')
  const missing=new Map(catalog.map(d=>[d.id,d]))
  const installed=new Set()
  const entries=modules.map(m=>{
    if(dynamic(m)){
      if(installed.size>=limit||installed.has(m.name)||!validInstance(m))throw Error('Ungültiges Community-Modul.')
      installed.add(m.name)
      return m
    }
    const def=missing.get(m?.name)
    if(!def||typeof m.enabled!=='boolean'||(def.required&&!m.enabled)||!record(m.config))
      throw Error('Unbekanntes, doppeltes oder ungültiges Modul.')
    missing.delete(def.id)
    const config={}
    for(const f of def.fields){
      const v=m.config[f.key]
      if(!validField(f,v))throw Error('Ungültige Einstellung für '+def.title+' · '+f.label)
      config[f.key]=f.type==='location'?{name:v.name,latitude:v.latitude,longitude:v.longitude}:v
    }
    return {name:def.id,enabled:m.enabled,config}
  })
  for(const d of missing.values())entries.push({name:d.id,enabled:d.required,config:{...d.defaults}})
  if(!entries.some(m=>m.enabled&&m.name===startModule))throw Error('Das Startmodul ist nicht aktiv.')
  const palette=Object.fromEntries(Object.keys(defaults.colors).map(k=>[k,colors[k]]))
  const result={version,name,hostname,timezone,rotationSeconds,startModule,colors:palette,modules:entries}
  if('adaptWeb' in data){
    if(typeof data.adaptWeb!=='boolean')throw Error('Ungültige Webdesign-Einstellung.')
    result.adaptWeb=data.adaptWeb
  }
  if('body' in data||'ring' in data){
    if(!hasCase(data))throw Error('Ungültige Farben für Gehäuse oder Ring.')
    result.body=data.body
    result.ring=data.ring
  }
  return result
}
