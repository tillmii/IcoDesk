import {validInterval} from './interval.js'

export const source='https://raw.githubusercontent.com/tillmii/IcoDesk/main/marketplace/catalog.json'
export const cacheKey='icodesk-catalog-v1'
export const onlineId=id=>typeof id==='string'&&/^net-[a-z0-9][a-z0-9-]{0,10}$/.test(id)
export const revision=n=>Number.isInteger(n)&&n>=1&&n<=65535
const text=(v,max)=>typeof v==='string'&&v.trim()&&v.length<=max&&!/[\x00-\x1f]/.test(v)
const maxBytes=65536

export function parseCatalog(raw){
  if(new TextEncoder().encode(raw).length>maxBytes)throw Error('Katalog zu groß')
  const data=JSON.parse(raw)
  if(data?.schema!==1||!Array.isArray(data.modules)||data.modules.length>64)throw Error('Unbekanntes Format')
  const ids=new Set()
  return data.modules.map(p=>{
    if(!onlineId(p?.id)||ids.has(p.id)||!revision(p.revision)||!text(p.title,32)||
       !text(p.description,180)||!['Fokus','Zeit','Gesundheit','Sport'].includes(p.category)||
       typeof p.color!=='string'||!/^#[0-9a-f]{6}$/i.test(p.color)||!validInterval(p.config)||
       Object.keys(p).length!==7)throw Error('Ungültiger Eintrag')
    ids.add(p.id)
    return p
  })
}

export async function fetchCatalog(request=fetch){
  return parseCatalog(await fetchText(source,maxBytes,request))
}
export async function fetchText(url,maxBytes,request=fetch){
  const res=await request(url,{credentials:'omit',referrerPolicy:'no-referrer',cache:'no-store',
    redirect:'error',signal:AbortSignal.timeout(8000)})
  if(!res.ok)throw Error('GitHub nicht erreichbar')
  const reader=res.body.getReader(),decoder=new TextDecoder('utf-8',{fatal:true})
  let raw='',bytes=0
  for(;;){
    const {value,done}=await reader.read()
    if(done)break
    bytes+=value.length
    if(bytes>maxBytes){await reader.cancel();throw Error('Katalog zu groß')}
    raw+=decoder.decode(value,{stream:true})
  }
  return raw+decoder.decode()
}

export function canUpdate(m,p){
  return onlineId(p.id)&&m.moduleId===p.id&&m.revision<p.revision
}
export function phaseUpdate(m,p){
  // Match repeated labels in order and keep the duration of each occurrence.
  const remaining=[...m.config.phases]
  const phases=p.config.phases.map(({label,seconds})=>{
    const i=remaining.findIndex(f=>f.label===label)
    return {label,seconds:i<0?seconds:remaining.splice(i,1)[0].seconds}
  })
  return {phases,reset:remaining.map(f=>f.label)}
}
export function updateInstance(m,p){
  if(!canUpdate(m,p))return
  m.config.phases=phaseUpdate(m,p).phases
  m.revision=p.revision
}
