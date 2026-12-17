const record=v=>v!==null&&typeof v==='object'&&!Array.isArray(v)
const integer=(v,min=-999999,max=999999)=>Number.isInteger(v)&&v>=min&&v<=max
const text=(v,n,empty=false)=>typeof v==='string'&&(empty||v.length>0)&&v.length<=n&&/^[ -~]*$/.test(v)
const key=k=>typeof k==='string'&&/^[a-zA-Z0-9_]{1,20}$/.test(k)&&!['constructor','prototype','__proto__'].includes(k)
const scalar=v=>integer(v)||text(v,64)||typeof v==='boolean'
const size=v=>new TextEncoder().encode(JSON.stringify(v)).length

export function field(f,v){
  switch(f.type){
    case 'checkbox':return typeof v==='boolean'
    case 'number':return integer(f.min)&&integer(f.max)&&integer(v,f.min,f.max)
    case 'color':return text(v,7)&&/^#[0-9a-f]{6}$/i.test(v)
    case 'text':return text(v,40,true)
    case 'select':return Array.isArray(f.options)&&f.options.length<=12&&f.options.every(s=>text(s,40))&&f.options.includes(v)
    case 'date':return text(v,10)&&/^20\d\d-\d\d-\d\d$/.test(v)&&Number.isFinite(Date.parse(v))&&new Date(v).toISOString().startsWith(v)
    case 'time':return text(v,5)&&/^([01]\d|2[0-3]):[0-5]\d$/.test(v)
    default:return false
  }
}
export function element(e){
  if(!record(e)||!integer(e.x,0,127)||!integer(e.y,0,159)||
    ('color'in e&&!text(e.color,64))||('visible'in e&&!scalar(e.visible))||
    ['fill','vertical'].some(k=>k in e&&typeof e[k]!=='boolean'))return false
  if(['progress','ring'].includes(e.type)&&(!scalar(e.value)||!scalar(e.max)))return false
  if('stroke'in e&&(!integer(e.stroke,1,9)||e.stroke%2===0))return false
  switch(e.type){
    case 'number':case 'text':return scalar(e.value)&&(!('size'in e)||integer(e.size,1,5))&&
      (!('decimals'in e)||integer(e.decimals,0,3))&&(!('align'in e)||['left','right','center'].includes(e.align))
    case 'line':return integer(e.x2,0,127)&&integer(e.y2,0,159)
    case 'rect':case 'progress':return integer(e.width,1,128)&&integer(e.height,1,160)
    case 'circle':case 'ring':return integer(e.radius,1,64)
    default:return false
  }
}
export function canPersist(d,k){
  if(!Object.hasOwn(d.state||{},k))return false
  for(const list of Object.values(d.actions||{})){
    if(!Array.isArray(list))return false
    if(list.some(a=>(a?.daily&&['done','streak','best'].includes(k))||(a?.pulseMs&&a.target===k)))return false
  }
  return true
}
export function setPersistent(d,k,enabled){
  const keys=new Set(d.persist)
  if(enabled&&canPersist(d,k))keys.add(k)
  else keys.delete(k)
  if(keys.size)d.persist=[...keys]
  else delete d.persist
}
export function validLayout(d,values){
  if(!record(d)||d.engine!=='layout-v1'||!text(d.id,32)||!text(d.title,18)||d.title.startsWith(' ')||
     !integer(d.version,1,65535)||size(d)>8192)return false
  const {settings=[],state={},actions={},layout}=d
  if(!Array.isArray(settings)||settings.length>12||!record(state)||Object.keys(state).length>16||
    !record(actions)||!Array.isArray(layout)||!layout.length||layout.length>32||!layout.every(element))return false
  if(values!==undefined&&(!record(values)||Object.keys(values).length!==settings.length))return false
  const used=new Set()
  for(const f of settings){
    if(!record(f)||!key(f.key)||used.has(f.key)||!text(f.label,48)||!field(f,f.default)||
      (values!==undefined&&!field(f,values[f.key])))return false
    used.add(f.key)
  }
  if(!Object.entries(state).every(([k,v])=>key(k)&&integer(v)))return false
  if('persist'in d&&(!Array.isArray(d.persist)||d.persist.length>16||
    new Set(d.persist).size!==d.persist.length||!d.persist.every(k=>key(k)&&canPersist(d,k))))return false
  return Object.entries(actions).every(([event,list])=>['onClick','onNewDay'].includes(event)&&
    Array.isArray(list)&&list.length<=16&&list.every(a=>record(a)&&key(a.target)&&Object.hasOwn(state,a.target)&&
    (!('daily'in a)||(a.daily===true&&event==='onClick'&&list.length===1&&a.type==='toggle'&&a.target==='done'&&Object.hasOwn(state,'streak')&&Object.hasOwn(state,'best')))&&
    (!('pulseMs'in a)||(a.type==='set'&&integer(a.pulseMs,100,60000)))&&
    (['reset','toggle'].includes(a.type)||(['set','increment','decrement'].includes(a.type)&&scalar(a.value)))))
}
export function layoutPackage(definition,category='Layout',color='#63edc1',description='Eigenes Display-Layout'){
  if(!validLayout(definition))throw Error('Ungültiges Layout')
  const values=Object.fromEntries((definition.settings||[]).map(f=>[f.key,f.default]))
  return {id:'layout',title:definition.title,category,color,description,
    config:{engine:'layout-v1',title:definition.title,values,definition}}
}
export async function expandLayouts(config,request=fetch){
  const cache=new Map()
  for(const m of config.modules){
    if(m.moduleId!=='layout')continue
    const c=m.config
    if(!/^[a-f0-9]{32}$/.test(c.key))throw Error('Ungültige Layout-ID')
    if(!cache.has(c.key)){
      const res=await request('/api/layout?key='+c.key,{cache:'no-store',signal:AbortSignal.timeout(10000)})
      if(!res.ok)throw Error('Layout fehlt')
      cache.set(c.key,await res.json())
    }
    c.definition=cache.get(c.key)
    if(!validLayout(c.definition,c.values))throw Error('Ungültiges Layout')
    delete c.key
  }
  return config
}
export async function compactLayouts(config,headers,request=fetch){
  const copy=JSON.parse(JSON.stringify(config)),cache=new Map()
  for(const m of copy.modules){
    if(m.moduleId!=='layout')continue
    const c=m.config,body=JSON.stringify(c.definition)
    if(!validLayout(c.definition,c.values))throw Error('Ungültiges Layout')
    if(!cache.has(body)){
      const response=await request('/api/layout',{method:'POST',headers:{...headers,'Content-Type':'application/json'},
        body,signal:AbortSignal.timeout(15000)})
      if(!response.ok)throw Error('Layout konnte nicht gespeichert werden ('+response.status+').')
      const {key}=await response.json()
      if(!/^[a-f0-9]{32}$/.test(key))throw Error('Ungültige Layout-ID')
      cache.set(body,key)
    }
    c.key=cache.get(body)
    delete c.definition
  }
  return copy
}

export function calendarDay(now,timezone){
  const date=new Date(now).toLocaleDateString('sv-SE',{timeZone:timezone==='UTC0'?'UTC':'Europe/Berlin'})
  return Date.parse(date)/86400000
}
export function syncDay(c,state,day){
  if(state.day===day)return
  if(state.day!==undefined)runEvent(c,state,'onNewDay')
  state.day=day
  if(!c.definition.actions?.onClick?.some(a=>a.daily))return
  state.vars??={...c.definition.state}
  const h=state.habit??={last:0,series:0,best:0}
  state.vars.done=Number(h.last===day)
  state.vars.streak=h.last===day||h.last===day-1?h.series:0
  state.vars.best=h.best
}
export function runEvent(c,state,event,timezone,now=Date.now()){
  if(event==='onClick')syncDay(c,state,calendarDay(now,timezone))
  const d=c.definition
  state.vars??={...d.state}
  for(const a of d.actions?.[event]||[]){
    const k=a.target,old=state.vars[k]
    if(a.daily){
      const h=state.habit
      if(h.last===state.day){
        h.last=--h.series?state.day-1:0
        h.best=h.previousBest
      }else{
        h.series=state.vars.streak+1
        h.last=state.day
        h.previousBest=h.best
        h.best=Math.max(h.series,h.best)
      }
      Object.assign(state.vars,{done:Number(h.last===state.day),streak:h.series,best:h.best})
      continue
    }
    if(a.pulseMs){
      state.expires??={}
      state.expires[k]=now+a.pulseMs
    }else if(state.expires)delete state.expires[k]
    const raw=resolve(a.value,c,state,{})
    const n=Math.max(-999999,Math.min(999999,parseInt(raw,10)||0))
    const result={increment:old+n,decrement:old-n,set:n,reset:d.state[k],toggle:Number(!old)}
    state.vars[k]=Math.max(-999999,Math.min(999999,result[a.type]))
  }
}
export function resolve(value,c,state,data){
  if(typeof value!=='string'||!value.startsWith('{{')||!value.endsWith('}}'))return value
  const k=value.slice(2,-2)
  const [scope,name]=k.split('.')
  const obj=scope==='state'?(state?.vars||c.definition.state):scope==='settings'?c.values:data
  const field=scope==='state'||scope==='settings'?name:k
  return obj&&Object.hasOwn(obj,field)?obj[field]:'--'
}
