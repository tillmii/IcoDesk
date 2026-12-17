import {bytes,problem,clone} from './editor.js'
import {field,layoutPackage,validLayout} from './layout.js'
import {fetchText,source} from './online.js'

export const firmware='0.9.11'
export const categories=['Uhren & Kalender','Wetter & Umwelt','Informationen','Produktivität','Gesundheit','Spiele & Unterhaltung','Dekoration','Werkzeuge']
export const licenses=['MIT','CC0-1.0','CC-BY-4.0','Apache-2.0']
export const communityKey='icodesk-community-v1'
const limit=256*1024
const semver=v=>typeof v==='string'&&/^(0|[1-9]\d{0,3})(\.(0|[1-9]\d{0,3})){2}$/.test(v)
const rank=v=>v.split('.').reduce((a,b)=>a*10000+Number(b),0)
const text=(v,n)=>typeof v==='string'&&v.trim()&&v.length<=n&&!/[\x00-\x1f]/.test(v)
export const identity=d=>d.release?d.author+'/'+d.id:d.id
export function pack(meta,doc){
  const manifest={...meta,engine:'layout-v1',minFirmware:firmware}
  const [author,id]=meta.id.split('/')
  const layout={...clone(doc),author,id,release:meta.version}
  delete layout.local
  const bundle={manifest,layout}
  unpack(bundle)
  return bundle
}
export function unpack({manifest:m,layout:d}){
  if(!m||typeof m.id!=='string'||!/^([a-z0-9](?:[a-z0-9-]{0,37}[a-z0-9])?)\/[a-z0-9][a-z0-9-]{0,31}$/.test(m.id)||
    !semver(m.version)||!semver(m.minFirmware)||m.engine!=='layout-v1'||!categories.includes(m.category)||
    !text(m.name,36)||!text(m.description,200)||!licenses.includes(m.license)||!text(m.changes,300)||
    !Array.isArray(m.tags)||m.tags.length>6||!m.tags.every(t=>text(t,24))||
    !/^#[a-f0-9]{6}$/i.test(m.color)||typeof m.color!=='string'||bytes(m)>2048)
    throw Error('Prüfe Autor, Modul-ID, Version, Beschreibung und Tags.')
  if(!validLayout(d)||d.local||typeof d.author!=='string'||d.author.includes('/')||d.release!==m.version||identity(d)!==m.id||d.id.includes('/')||problem(d))
    throw Error('Layout, Verweise oder Paketgröße ungültig.')
  return {...layoutPackage(d,m.category,m.color,m.description),title:m.name,manifest:m,
    compatible:rank(m.minFirmware)<=rank(firmware)}
}
export function parseCommunity(raw){
  if(new TextEncoder().encode(raw).length>limit)throw Error('Katalog zu groß')
  const {schema,modules}=JSON.parse(raw)
  if(schema!==1||!Array.isArray(modules)||modules.length>128)throw Error('Ungültiger Katalog')
  const list=modules.map(unpack)
  if(new Set(list.map(p=>p.manifest.id)).size!==list.length)throw Error('Doppelte ID')
  return list
}
export async function fetchCommunity(request=fetch){
  const raw=await fetchText(source.replace('catalog.json','community.json'),limit,request)
  return {list:parseCommunity(raw),raw}
}
export function upgrade(m,p){
  const old=m.config.definition
  if(!p.manifest||!p.compatible||!semver(old?.release)||identity(old)!==p.manifest.id||
    rank(old.release)>=rank(p.manifest.version))return
  const config=clone(p.config),reset=[]
  config.title=m.config.title
  for(const f of old.settings||[]){
    const next=config.definition.settings?.find(n=>n.key===f.key)
    if(next?.type===f.type&&field(next,m.config.values[f.key]))config.values[f.key]=m.config.values[f.key]
    else reset.push(f.label)
  }
  return {config,reset}
}
export function privateCopy(doc){
  const copy=clone(doc)
  delete copy.release
  copy.local=true
  return copy
}
