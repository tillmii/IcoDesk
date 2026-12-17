import focus from './community/pomodoro.json' with {type:'json'}
import breathe from './community/atempause.json' with {type:'json'}
import {onlineId,revision} from './online.js'
import {validLayout} from './layout.js'
import {validInterval} from './interval.js'

export const limit=8
const interval=(title,...steps)=>({engine:'interval-v1',title,phases:steps.map(([label,seconds])=>({label,seconds}))})
export const packages=[
  ['pomodoro','Pomodoro','Fokus','#ff947e','25 Minuten konzentriert arbeiten, dann fünf Minuten Pause.',focus],
  ['breath','Atempause','Gesundheit','#65ebc5','Vier Sekunden einatmen und sechs Sekunden ausatmen.',breathe],
  ['world','Weltzeituhr','Zeit','#95bbff','Eine zweite Uhr mit festem UTC-Versatz ohne Sommerzeit.',{engine:'world-v1',title:'Tokio',offset:540}],
  ['water','Trink-Erinnerung','Gesundheit','#6cd8ff','Erinnert dich auf dem Display ans Trinken. Aktiviere die Rotation, um sie regelmäßig zu sehen.',{engine:'reminder-v1',title:'Wasser',minutes:60}],
  ['training','Intervalltraining','Sport','#ffca66','Wechsle zwischen Belastung und Erholung.',interval('Training',['Aktiv',40],['Erholung',20])],
  ['countdown','Countdown','Zeit','#c5a4ff','Kalendertage bis zu einem Datum oder seit einem Ereignis.',{engine:'countdown-v1',title:'Neujahr',date:(new Date().getFullYear()+1)+'-01-01'}],
  ['coffee','Kaffeetimer','Fokus','#e7b895','Vier Minuten Ziehzeit und eine kurze Phase zum Servieren.',interval('Kaffee',['Ziehen',240],['Servieren',30])],
  ['stopwatch','Stoppuhr','Sport','#f7a4cd','Miss die verstrichene Zeit, auch während andere Module sichtbar sind.',{engine:'stopwatch-v1',title:'Stoppuhr'}]
].map(([id,title,category,color,description,config])=>({id,title,category,color,description,config}))
export const extras=[
  {id:'life',title:'Life Counter',category:'Zeit',color:'#b8a5ff',description:'Zähle die Tage seit deinem persönlichen Startdatum.',config:{engine:'countdown-v1',title:'Life Counter',date:'2000-01-01'}},
  {id:'focus',title:'Focus Timer',category:'Fokus',color:'#7aecd1',description:'15 Minuten Fokus und eine Minute zum Durchatmen.',config:interval('Focus Timer',['Fokus',900],['Pause',60])}
]
const custom={id:'custom',title:'Intervalltimer',description:'Eigene Intervallfolge',config:{engine:'interval-v1'}}
export function definition(m){
  if(m.moduleId==='layout')return {id:'layout',title:m.config.definition?.title||'Layout',description:'Display-Layout',config:{engine:'layout-v1'}}
  if(onlineId(m.moduleId))return {...custom,id:m.moduleId,title:'GitHub · '+m.moduleId.slice(4)}
  if(m.name==='Community')return packages.slice(0,2).find(p=>p.title===m.config?.title)||custom
  return [...packages,...extras].find(p=>p.id===m.moduleId)||(m.moduleId==='custom'?custom:null)
}
export const dynamic=m=>typeof m?.name==='string'&&(m.name==='Community'||m.name.startsWith('m-'))
export function validInstance(m){
  const c=m.config
  if(typeof m.enabled!=='boolean'||!c||typeof c.title!=='string'||!/^[!-~][ -~]{0,17}$/.test(c.title))return false
  if(m.name==='Community')return Object.keys(m).length===3&&validInterval(c)
  if(onlineId(m.moduleId)&&!revision(m.revision))return false
  if(!/^m-[a-z0-9-]{1,22}$/.test(m.name)||Object.keys(m).length!==(onlineId(m.moduleId)?5:4)||!c.engine||definition(m)?.config.engine!==c.engine)return false
  if(m.moduleId==='layout')return Object.keys(c).length===4&&!!c.values&&validLayout(c.definition,c.values)
  if(Object.keys(c).length!==(c.engine==='stopwatch-v1'?2:3))return false
  switch(c.engine){
    case 'interval-v1':return validInterval(c)
    case 'world-v1':return Number.isInteger(c.offset)&&c.offset>=-720&&c.offset<=840
    case 'reminder-v1':return Number.isInteger(c.minutes)&&c.minutes>=1&&c.minutes<=1440
    case 'countdown-v1':return typeof c.date==='string'&&/^20\d\d-\d\d-\d\d$/.test(c.date)&&Number.isFinite(Date.parse(c.date))&&new Date(c.date).toISOString().startsWith(c.date)
    case 'stopwatch-v1':return true
    default:return false
  }
}
export function createInstance(pkg,modules){
  const entries=modules.filter(dynamic)
  if(entries.length>=limit)return
  let name
  do{name='m-'+Array.from(crypto.getRandomValues(new Uint32Array(2)),n=>n.toString(36)).join('-')}
  while(entries.some(m=>m.name===name))
  const config=JSON.parse(JSON.stringify(pkg.config))
  for(let n=2;entries.some(m=>m.config.title===config.title);n++){
    const suffix=' '+n
    config.title=pkg.config.title.slice(0,18-suffix.length)+suffix
  }
  return {name,moduleId:pkg.id,enabled:true,config,...(onlineId(pkg.id)?{revision:pkg.revision}:{})}
}
export function hint(c){
  switch(c.engine){
    case 'layout-v1':
      if(c.definition.actions?.onClick?.some(a=>a.daily))return 'Flamme: aktuelle Serie. Pokal: Rekord. Erneut tippen macht den heutigen Haken rückgängig. Nur installierte Tracker speichern auf dem Gerät.'
      if(c.definition.persist?.length)return 'Nach Neustart gespeichert · '+c.definition.persist.join(', ')+'. Die Vorschau bleibt temporär.'
      return c.definition.actions?.onClick?'Tippen führt die Klickaktion aus. Zähler laufen im RAM.':'Layout mit dynamischen Werten.'
    case 'interval-v1':return 'Tippen startet oder pausiert die wiederholte Folge.'
    case 'stopwatch-v1':return 'Tippen startet oder pausiert. Deaktivieren und speichern setzt zurück.'
    case 'reminder-v1':return 'Tippen bestätigt das Trinken und startet die Zeit neu.'
    case 'world-v1':return 'UTC-Versatz in Minuten, z. B. 330 für Indien.'
    case 'countdown-v1':return 'Das Datum bezieht sich auf die Gerätezeitzone.'
  }
}
