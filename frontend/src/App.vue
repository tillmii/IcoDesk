<script setup>
import {webTheme} from './webTheme.js'
import PinFields from './PinFields.vue'
import {compactLayouts,runEvent} from './layout.js'
import {computed,ref,watch,onMounted,onUnmounted} from 'vue'
import ModuleFields from './ModuleFields.vue'
import {trialEntry,trialSession} from './trial.js'
import LayoutEditor from './LayoutEditor.vue'
import {fromInstance} from './editor.js'
import Marketplace from './Marketplace.vue'
import {definition,dynamic,hint,createInstance,validInstance,limit} from './marketplace.js'
import Device from './Device.vue'
import {useDisplay} from './useDisplay.js'
import {defaultCase,deviceModel,syncCase} from './appearance.js'
import {usePinPrompt} from './usePinPrompt.js'
import {turnDirection} from './display.js'
import Location from './Location.vue'
import SystemPanel from './SystemPanel.vue'
import defaults from './config.json'
import catalog from './catalog.json'
const {device}=defineProps(['device'])
const native=Object.fromEntries((device?.catalog||catalog).map(d=>[d.id,d]))
const dialog=ref(),pin=ref(''),error=ref(''),busy=ref(false),restartHost=ref('')
const backup=ref(null)
function restore(config){
  if(busy.value||restartHost.value)return
  if(device&&!live.value)return unlock()
  backup.value=config
  pin.value='';error.value=''
  dialog.value.showModal()
}
const caseKey='icodesk-case'
const key='icodesk-preview-1'
function initial(){
  const cfg=structuredClone(defaults)
  cfg.modules=[3,1,0,2].map(i=>cfg.modules[i])
  return {...cfg,...defaultCase}
}
function read(){
  if(device){
    let legacy
    try{legacy=JSON.parse(localStorage.getItem(caseKey))}catch{}
    return deviceModel(device.config,legacy)
  }
  try{return JSON.parse(localStorage.getItem(key))||initial()}catch{return initial()}
}
const model=ref(read()), saved=ref(JSON.stringify(model.value))
onMounted(()=>{
  watch(()=>webTheme(model.value),(theme,previous={})=>{
    const style=document.documentElement.style
    for(const key in previous)if(!(key in theme))style.removeProperty(key)
    for(const key in theme)style.setProperty(key,theme[key])
  },{immediate:true})
})
let caseTimer,readingCase=false
async function refreshCase(){
  if(document.hidden||readingCase||busy.value||restartHost.value)return
  readingCase=true
  const before=saved.value
  try{
    const res=await fetch('/api/config',{cache:'no-store',signal:AbortSignal.timeout(5000)})
    if(!res.ok)return
    const remote=await res.json()
    if(busy.value||saved.value!==before)return
    const baseline=JSON.parse(before)
    syncCase(model.value,baseline,remote)
    saved.value=JSON.stringify(baseline)
  }catch{ /* Keep the current colors while offline. */ }
  finally{readingCase=false}
}
onMounted(()=>{
  if(!device)return
  document.addEventListener('visibilitychange',refreshCase)
  caseTimer=setInterval(refreshCase,10000)
})
onUnmounted(()=>{
  document.removeEventListener('visibilitychange',refreshCase)
  clearInterval(caseTimer)
})
const defs=computed(()=>{
  const result={...native}
  for(const m of model.value.modules.filter(dynamic)){
    const pkg=definition(m)
    result[m.name]={...pkg,title:m.config.title||pkg.title,version:m.config.definition?.version||m.revision||1,fields:[]}
  }
  return result
})
const states=ref({})
watch(()=>model.value.modules.filter(dynamic).filter(m=>m.enabled).map(m=>m.name),names=>{
  if(device)return
  for(const key in states.value)if(!names.includes(key))delete states.value[key]
  for(const m of model.value.modules)if(names.includes(m.name)&&!states.value[m.name])
    states.value[m.name]={elapsed:0,started:m.config.engine==='reminder-v1'?Date.now():0}
},{immediate:true})
const editor=ref()
function editLayout(config){
  editor.value.open(fromInstance(config))
  tab.value='Editor'
}
function install(pkg){
  const entry=createInstance(pkg,model.value.modules)
  if(!entry)return notify('Alle acht Plätze sind belegt.')
  model.value.modules.push(entry)
  choose(entry.name)
  if(tab.value==='Editor'){
    tab.value='Module'
    expanded.value=entry.name
  }
  notify(entry.config.title+' hinzugefügt. Zum Übernehmen speichern.')
}
function removeCommunity(name){
  if(active.value.length===1&&active.value[0].name===name)return notify('Aktiviere zuerst ein anderes Modul.')
  model.value.modules=model.value.modules.filter(m=>m.name!==name)
  if(model.value.startModule===name)model.value.startModule=active.value[0].name
  expanded.value=''
  if(selected.value===name)selected.value=model.value.startModule
  notify('Zum Entfernen bitte speichern.')
}
// Older configurations omit adaptWeb, which defaults to enabled.
const snapshot=config=>JSON.stringify({adaptWeb:true,...config})
const dirty=computed(()=>snapshot(model.value)!==snapshot(savedModel.value))
const tab=ref('Module'),selected=ref(model.value.modules.find(m=>m.enabled).name),expanded=ref(''),alternate=ref(false)
const trial=ref(null),trialDialog=ref(),trialSelected=ref(false),trialReady=ref(false)
const trialValid=computed(()=>trial.value&&validInstance(trial.value))
const full=computed(()=>model.value.modules.filter(dynamic).length>=limit)
const item=computed(()=>trialSelected.value?trial.value:model.value.modules.find(m=>m.name===selected.value))
const active=computed(()=>model.value.modules.filter(m=>m.enabled))
const step=ref(0), enlarged=ref(false), message=ref(''),dragging=ref(''),over=ref('')
let timeout
const unlocking=ref(false),pinFields=ref(),cooldown=ref(false)
let retryTimer
function clearRetry(){
  clearTimeout(retryTimer)
  cooldown.value=false
}
onUnmounted(clearRetry)
const prompt=usePinPrompt()
const savedModel=computed(()=>JSON.parse(saved.value))
const palette=colors=>['background','foreground','accent','danger'].map(k=>colors[k]).join('')
const draftColors=computed(()=>{
  const next=palette(model.value.colors)
  return next===palette(savedModel.value.colors)?'':next
})
const editorDraft=ref(),inline=ref(false),previewError=ref('')
const visible=ref(true)
const {live,canvas,index:liveIndex,status:liveStatus,fps,streaming,shell,motion,start,lock,authHeaders,send,paint}=useDisplay(notify,()=>draftColors.value)
const connecting=ref(!!device)
onMounted(async()=>{
  if(!device)return
  try { await start() } catch { notify('Bitte Gerät erneut freischalten.') }
  finally { connecting.value=false }
  if(!live.value)unlock()
})
const installed=computed(()=>JSON.parse(saved.value).modules.filter(m=>m.enabled))
const liveItem=computed(()=>installed.value[liveIndex.value])
const highlighted=computed(()=>device ? (live.value?liveItem.value?.name:null) : selected.value)
let lastTurn=0, turnTime=0
watch([live,liveIndex],([enabled,to],[wasLive,from])=>{
  if(enabled && wasLive && !streaming.value){
    const hint=performance.now()-turnTime<1500 ? lastTurn : 0
    step.value+=turnDirection(from,to,installed.value.length+(trial.value?1:0),hint)
  }
  lastTurn=0
})
let session,pendingPackage,original,released=Promise.resolve()
const editorReady=computed(()=>inline.value&&trialReady.value&&liveIndex.value===installed.value.length&&!liveStatus.value)
function refreshEditor(){
  if(!live.value)return unlock()
  if(!editorDraft.value||tab.value!=='Editor'||!visible.value)return
  previewError.value=''
  if(!trial.value)beginTrial(editorDraft.value,true)
  else if(inline.value)trial.value=trialEntry(editorDraft.value)
}
watch([tab,live,visible,editorDraft],()=>{
  if(!device)return
  if(tab.value!=='Editor'||!live.value||!visible.value||!editorDraft.value){
    if(inline.value)endTrial()
    if(tab.value!=='Editor')editorDraft.value=null
    return
  }
  if(!previewError.value||inline.value)refreshEditor()
})
function personalize(pkg){
  editorDraft.value=pkg
  if(!inline.value)return beginTrial(pkg)
  inline.value=false
  trial.value=trialEntry(pkg)
  trialDialog.value.showModal()
}
function cancelPersonalization(){
  if(device&&live.value&&tab.value==='Editor'&&editorDraft.value&&trial.value){
    inline.value=true
    trial.value=trialEntry(editorDraft.value)
    trialDialog.value.close()
  }else endTrial()
}
function beginTrial(pkg,preview=false){
  if(device&&!live.value){pendingPackage=pkg;unlock();return}
  inline.value=preview
  original={selected:selected.value,alternate:alternate.value}
  trial.value=trialEntry(pkg)
  trialSelected.value=!device
  trialReady.value=!device
  alternate.value=false
  states.value['m-trial']={elapsed:0,started:trial.value.config.minutes?Date.now():0}
  if(!preview)trialDialog.value.showModal()
  if(device){
    // A previous RAM preview may still be releasing the single device slot.
    const previous=released
    const current=trialSession(authHeaders(),message=>{
      if(session!==current)return
      if(inline.value)previewError.value=message
      else notify(message)
      endTrial()
    },async(...args)=>{await previous;return fetch(...args)},message=>{
      if(session!==current)return
      if(inline.value)previewError.value=message
      else if(message)notify(message)
    })
    session=current
    current.start(trial.value).then(()=>{if(session===current)trialReady.value=true})
  }
}
function endTrial(){
  if(!trial.value)return
  inline.value=false
  if(session)released=session.stop()
  session=null
  selected.value=original.selected
  alternate.value=original.alternate
  trialSelected.value=false
  trial.value=null
  delete states.value['m-trial']
  trialDialog.value?.close()
}
function installTrial(){
  if(!trialValid.value||full.value)return
  const {moduleId:id,config,revision}=trial.value
  endTrial()
  install({id,config,revision})
}
watch(trial,(entry,previous)=>{
  if(!entry||!previous)return
  if(device)session?.change(trialValid.value?entry:null)
  else {
    trialSelected.value=true
    states.value['m-trial']={elapsed:0,started:entry.config.minutes?Date.now():0}
  }
},{deep:true})
watch(live,enabled=>{if(device&&!enabled)endTrial()})
function hideTrial(){
  visible.value=!document.hidden
  if(!visible.value)endTrial()
}
onMounted(()=>{
  window.addEventListener('pagehide',endTrial)
  document.addEventListener('visibilitychange',hideTrial)
})
onUnmounted(()=>{
  window.removeEventListener('pagehide',endTrial)
  document.removeEventListener('visibilitychange',hideTrial)
  session?.stop()
})
function unlock(){
  if(live.value||connecting.value||dialog.value.open)return
  unlocking.value=true
  pin.value='';error.value=''
  dialog.value.showModal()
  prompt.open()
}
function navigate(dir){
  if(!device)return turn(dir)
  if(!live.value)return unlock()
  lastTurn=dir
  turnTime=performance.now()
  send(dir<0?'left':'right')
}
function tap(){
  if(live.value)send('tap')
  else if(device)unlock()
  else if(dynamic(item.value)){
    const state=states.value[item.value.name],engine=item.value.config.engine
    if(!state)return
    if(engine==='layout-v1')runEvent(item.value.config,state,'onClick',model.value.timezone)
    else if(engine==='reminder-v1')state.started=Date.now()
    else if(engine==='interval-v1'||engine==='stopwatch-v1'){
      if(state.started){state.elapsed+=Date.now()-state.started;state.started=0}
      else state.started=Date.now()
    }
  }else alternate.value=!alternate.value
}
function notify(s){message.value=s;clearTimeout(timeout);timeout=setTimeout(()=>message.value='',3000)}
function choose(name,dir){
  if(device)return
  if(name===selected.value)return
  const index=n=>model.value.modules.findIndex(m=>m.name===n)
  step.value+=dir||Math.sign(index(name)-index(selected.value))
  selected.value=name;alternate.value=false
}
function turn(dir){
  const list=trial.value?[...active.value,trial.value]:active.value,i=list.indexOf(item.value)
  if(trial.value){
    const next=list[(i+dir+list.length)%list.length]
    trialSelected.value=next===trial.value
    if(!trialSelected.value)selected.value=next.name
    alternate.value=false
    step.value+=dir
    return
  }
  choose(list[i<0?0:(i+dir+list.length)%list.length].name,dir)
}
function toggle(m){
  if(m.enabled&&active.value.length===1)return
  m.enabled=!m.enabled
  if(!m.enabled&&model.value.startModule===m.name)model.value.startModule=active.value[0].name
  if(!m.enabled&&m===item.value)turn(1)
}
function move(id,to){
  const arr=model.value.modules,from=arr.findIndex(m=>m.name===id)
  if(from>=0&&to>=0&&to<arr.length)arr.splice(to,0,arr.splice(from,1)[0])
  dragging.value=over.value=''
}
function touchMove(e){
  const {clientX,clientY}=e.touches[0]
  over.value=document.elementFromPoint(clientX,clientY)?.closest('article')?.dataset.id||''
}
function touchEnd(){
  move(dragging.value,model.value.modules.findIndex(m=>m.name===over.value))
}
let rotation
watch([()=>model.value.rotationSeconds,selected,expanded,dragging,live,()=>!!trial.value],([seconds])=>{
  clearInterval(rotation)
  if(!trial.value&&!device&&seconds>=1&&seconds<=86400&&!expanded.value&&!dragging.value)
    rotation=setInterval(()=>turn(1),seconds*1000)
},{immediate:true})
onUnmounted(()=>{clearInterval(rotation);clearTimeout(timeout)})
function save(){
  if(!dirty.value||busy.value||restartHost.value)return
  const bad=model.value.modules.find(m=>dynamic(m)&&!validInstance(m))
  if(bad){
    tab.value='Module'
    expanded.value=bad.name
    notify('Prüfe Titel, Zeiten und Phasen. Verwende druckbare ASCII-Zeichen.')
    return
  }
  if(device){
    if(!live.value)return unlock()
    backup.value=null
    pin.value='';error.value=''
    dialog.value.showModal()
    return
  }
  if(!model.value.name.trim()||!model.value.hostname.match(/^[a-z0-9](?:[a-z0-9-]*[a-z0-9])?$/i)||
     !Number.isInteger(model.value.rotationSeconds)||model.value.rotationSeconds<0||model.value.rotationSeconds>86400){
    tab.value='Gerät';notify('Bitte prüfe die Geräteeinstellungen.');return
  }
  for(const m of model.value.modules){
    if(defs.value[m.name].fields.some(f=>f.type==='number'&&(!Number.isInteger(m.config[f.key])||m.config[f.key]<f.min||m.config[f.key]>f.max))){
      tab.value='Module';notify('Bitte prüfe die Optionen für '+defs.value[m.name].title+'.');return
    }
  }
  try{localStorage.setItem(key,JSON.stringify(model.value));saved.value=JSON.stringify(model.value);notify('Vorschau im Browser gespeichert.')}
  catch{notify('Speichern im Browser nicht verfügbar.')}
}
async function submitPin(){
  if(busy.value||cooldown.value||(unlocking.value&&!/^\d{6}$/.test(pin.value)))return
  busy.value=true
  error.value=''
  if(unlocking.value){
    try{
      await start(pin.value)
      dialog.value.close()
      if(pendingPackage)beginTrial(pendingPackage)
    }catch(e){
      if(['403','429'].includes(e.message)){
        cooldown.value=true
        retryTimer=setTimeout(()=>{
          cooldown.value=false
          error.value='Bitte erneut eingeben.'
          pinFields.value?.reset()
        },3100)
      }
      pinFields.value?.reset()
      error.value=({'403':'Falsche PIN. Bitte nach 3 Sekunden erneut versuchen.','429':'Bitte warte 3 Sekunden.','503':'Bildspeicher nicht verfügbar.'})[e.message]||'Livebild nicht erreichbar.'
    }finally{pin.value='';busy.value=false}
    return
  }
  const config=backup.value?deviceModel(backup.value,savedModel.value):model.value
  try{
    const wire=await compactLayouts(config,authHeaders())
    const response=await fetch('/api/config',{
      method:'PUT',headers:{'Content-Type':'application/json',...authHeaders()},
      body:JSON.stringify(wire),signal:AbortSignal.timeout(20000)
    })
    if(!response.ok){
      error.value=({400:'Prüfe Gerätename, Hostname und Moduloptionen.',403:'Falsche PIN. Bitte nach 3 Sekunden erneut versuchen.',429:'Bitte warte 3 Sekunden.',413:'Konfiguration zu groß.',500:'Speichern fehlgeschlagen. Prüfe den Gerätespeicher.'})[response.status]||'Speichern fehlgeschlagen.'
      return
    }
    const result=await response.json()
    if(backup.value){
      model.value=config
      selected.value=config.startModule
      expanded.value='';alternate.value=false
    }
    saved.value=JSON.stringify(model.value)
    if(result.restart)restartHost.value=config.hostname
    else{dialog.value.close();notify(backup.value?'Konfiguration wiederhergestellt.':'Auf dem IcoDesk gespeichert.')}
  }catch(e){error.value=e.message?.startsWith('Layout')?e.message:'Keine Bestätigung erhalten. Prüfe die Verbindung und lade die Seite neu.'}
  finally{pin.value='';busy.value=false}
}
function revert(){
  model.value=JSON.parse(saved.value);expanded.value=''
  selected.value=active.value[0].name;alternate.value=false;notify('Änderungen verworfen.')
}
const themes=[['Mint','#081718','#ffffff','#58efc5','#ff766e'],['Flieder','#201b31','#fffaff','#c0a3ff','#ff8499'],['Sonne','#211b14','#fff6e3','#ffc857','#ee7755'],['Eis','#ecf6ff','#152c40','#1672ad','#df3946']]
const colorNames={background:'Hintergrund',foreground:'Text',accent:'Akzent',danger:'Warnung'}
function theme(t){Object.keys(colorNames).forEach((k,i)=>model.value.colors[k]=t[i+1]);model.value.ring=t[3]}
const places=[['Berlin',52.52437,13.41053],['Bayreuth',49.95,11.58],['Hamburg',53.55,9.99],['München',48.14,11.58],['Dresden',51.05,13.74],['Erfurt',50.98,11.03],['Köln',50.94,6.96],['Leipzig',51.34,12.37]]
function pick(obj,key,name){
  const [city,latitude,longitude]=places.find(p=>p[0]===name)
  obj[key]={name:city,latitude,longitude}
}
watch(tab,()=>{expanded.value='';previewError.value=''},{flush:'sync'})
</script>

<template>
<div class="app" @keydown.esc="enlarged=false">
<header><div class="wrap flex items-center justify-between">
  <div class="brand flex items-center gap-3"><Icon name="brand" size="36"/>IcoDesk</div>
  <nav class="flex" aria-label="Konfigurator"><button v-for="n in ['Gerät','Module','Marketplace','Editor','Design','System']" :key="n" :aria-pressed="tab===n" @click="tab=n"><Icon :name="n" size="18"/>{{n}}</button></nav>
  <span class="demo" :class="{live:device}"><i></i>{{device?'Gerätemodus':'Demo-Modus'}}</span>
</div></header>
<Teleport to="body">
<dialog ref="trialDialog" class="trial" aria-labelledby="trial-title" @cancel.prevent="cancelPersonalization">
  <div class="trial-grid">
    <div>
      <span class="count">{{device?'Live':'Demo'}} · Personalisieren</span>
      <h2 id="trial-title">{{trial?.config.title||'Personalisieren'}}</h2>
      <div id="trial-view" @keydown.left.prevent="navigate(-1)" @keydown.right.prevent="navigate(1)"></div>
      <p v-if="trial">{{!trialReady?'Verbinde …':device?liveStatus||liveItem?.config.title||native[liveItem?.name]?.title||trial.config.title:defs[item.name]?.title||trial.config.title}}</p>
    </div>
    <div class="options" v-if="trial">
      <p>{{hint(trial.config)}}</p>
      <ModuleFields :m="trial"/>
      <p v-if="!trialValid" role="alert">Prüfe Zeiten und Datum. Titel und Phasen benötigen druckbare ASCII-Zeichen ohne führendes Leerzeichen.</p>
      <p v-if="full">Alle Plätze sind belegt. Ausprobieren ist weiterhin möglich.</p>
      <p v-else>Mit „Installieren“ übernimmst du diese Einstellungen in deinen Entwurf.</p>
    </div>
  </div>
  <div class="trial-actions">
    <button type="button" @click="cancelPersonalization">Abbrechen</button>
    <button type="button" class="primary" :disabled="!trialValid||!trialReady||full" @click="installTrial">Installieren</button>
  </div>
</dialog>
</Teleport>
<LayoutEditor ref="editor" v-show="tab==='Editor'" :active="tab==='Editor'" :model="model" :full="full"
  :device="!!device" :connected="live" :ready="editorReady"
  :status="previewError||liveStatus||(inline&&trialReady&&!editorReady?'Entwurf nicht auf dem Display':'')"
  @preview="editorDraft=$event" @retry="refreshEditor" @tap="send('tap')" @install="personalize"/>
<form class="wrap" @submit.prevent="save" v-show="tab!=='Editor'">
<div class="heading flex justify-between items-center"><h1>{{tab==='Marketplace'?'Marketplace':'Konfigurator'}}</h1>
  <div class="flex items-center gap-3"><button class="undo" type="button" aria-label="Änderungen verwerfen" title="Änderungen verwerfen" :disabled="!dirty" @click="revert"><Icon name="reset" size="18"/></button>
  <button class="save" type="submit" aria-label="Speichern" :title="dirty?'Speichern':'Keine offenen Änderungen'"
          :disabled="!dirty||busy||!!restartHost"><Icon name="save" size="19"/></button></div>
</div>
<Marketplace @edit="editLayout" v-if="tab==='Marketplace'" :model="model" :live="!!device" :dirty="dirty" @try="beginTrial" @manage="tab='Module'"/>
<main v-show="tab!=='Marketplace'">
<section class="stage" :class="{enlarged}" @keydown.left.prevent="navigate(-1)" @keydown.right.prevent="navigate(1)">
  <div class="stagehead flex items-center justify-between">
    <div v-if="device" class="stream" :class="{online:live&&!liveStatus}">
      <i/>{{connecting?'Verbinde …':!live?'Gesperrt':liveStatus?'Pausiert':'Live'}}
      <small v-if="live&&!liveStatus" :title="(streaming?'WebSocket':'HTTP')+' · Neue Gerätebilder pro Sekunde'+(streaming&&motion?' · Letzter Übergang '+motion:'')">{{fps.toFixed(1).replace('.',',')}} FPS</small>
      <button v-if="live" type="button" aria-label="Gerät sperren" title="Gerät sperren" @click="lock"><Icon name="lock" size="15"/></button>
    </div>
    <span v-else class="flex items-center gap-2"><Icon name="eye" size="18"/>Vorschau</span>
    <button type="button" :aria-label="enlarged?'Verkleinern':'Vergrößern'" @click="enlarged=!enlarged"><Icon :name="enlarged?'close':'expand'" size="18"/></button>
  </div>
  <Teleport to="#trial-view" :disabled="!trial||inline">
  <div class="scene">
    <button type="button" class="arrow" aria-label="Vorheriges Modul" @click="navigate(-1)"><Icon name="left"/></button>
    <Device type="button" :model="model" :item="item" :state="states[item.name]" :step="step" :shell="streaming?shell:0" :alternate="alternate" @turn="navigate" @click="tap">
      <template v-if="device">
        <canvas v-if="live" ref="canvas" @vue:mounted="paint" class="lcd" width="128" height="160" aria-label="Livebild des IcoDesk"/>
        <span v-else class="lcd locked"><Icon name="lock" size="24"/>{{connecting?'Verbinde …':'Freischalten'}}</span>
      </template>
    </Device>
    <button type="button" class="arrow" aria-label="Nächstes Modul" @click="navigate(1)"><Icon name="right"/></button>
  </div>
  </Teleport>
  <div v-if="device&&!live" class="caption"><button type="button" class="primary" :disabled="connecting" @click="unlock">Gerät freischalten</button></div>
  <div v-else-if="live" class="caption">
    <strong>{{liveItem?.config.title||defs[liveItem?.name]?.title||'IcoDesk'}}</strong>
    <p>{{liveStatus||(draftColors?'Testfarben · Zum Behalten speichern':'128 × 160 Pixel · Steuerung am Gerät')}}</p>
  </div>
  <template v-else>
  <div class="triangles flex justify-center"><button type="button" v-for="m in model.modules" :key="m.name" :aria-label="'Vorschau '+defs[m.name].title" :aria-pressed="m===item" :class="{off:!m.enabled}" @click="choose(m.name)"><span/></button></div>
  <div class="caption"><strong>{{defs[item.name].title}}</strong><span v-if="!item.enabled"> · inaktiv</span><p>{{dynamic(item)?hint(item.config):item.name==='WiFi'?'Beispieldaten':item.name==='Logo'?'Tippen zum Pausieren oder Starten':item.name==='Weather'?'Beispieldaten · Tippen für '+(!!item.config.forecast!==alternate?'aktuell':'morgen'):'Tippen für '+(!!item.config.showDate!==alternate?'Uhrzeit':'Datum')}}</p></div>
  </template>
</section>
<section class="panel">
  <SystemPanel :dirty="dirty" v-if="tab==='System'" :live="!!device" :catalog="device?.catalog" @restore="restore"/>
  <template v-else-if="tab==='Module'">
    <div class="flex items-center justify-between"><h2>Module</h2><span class="count">{{active.length}} von {{model.modules.length}} aktiv</span></div>
    <p>Ziehe die Module in die gewünschte Reihenfolge.</p>
    <div class="cards">
    <article v-for="(m,i) in model.modules" :key="m.name" :data-id="m.name" :class="{inactive:!m.enabled,selected:highlighted===m.name,over:over===m.name}" :aria-current="highlighted===m.name?'true':undefined" @dragover.prevent="over=m.name" @drop.prevent="move(dragging,i)">
      <div class="row">
        <span draggable="true" class="drag touch-none" title="Verschieben" @touchstart.prevent="dragging=m.name" @touchmove.prevent="touchMove" @touchend.prevent="touchEnd" @touchcancel="dragging=over=''" @dragstart="dragging=m.name;$event.dataTransfer.setData('text/plain',m.name)" @dragend="dragging=over=''"><Icon name="drag"/></span>
        <button type="button" class="module" @click="choose(m.name);expanded=expanded===m.name?'':m.name" :aria-expanded="expanded===m.name">
          <span class="tile" :class="m.name"><Icon :name="dynamic(m)?'Marketplace':m.name" size="23" /></span>
          <span class="meta"><strong>{{defs[m.name].title}}</strong><small>{{dynamic(m)?'Marketplace · '+definition(m).title:m.name==='Weather'?m.config.location.name:m.name==='Logo'?(m.config.animate?'Animiert':'Statisch'):m.name==='DateTime'?'Zeit und Datum':'Status und PIN'}}</small></span>
        </button>
        <span v-if="defs[m.name].required" class="fixedmodule" title="Immer aktiv"><Icon name="lock" size="16"/></span>
        <button v-else type="button" class="switch" role="switch" :disabled="m.enabled&&active.length===1" :title="m.enabled&&active.length===1?'Mindestens ein Modul muss aktiv bleiben':undefined" :aria-label="defs[m.name].title+' aktiv'" :aria-checked="m.enabled" @click="toggle(m)"></button>
        <button type="button" class="chev" :aria-label="defs[m.name].title+' Optionen'" @click="choose(m.name);expanded=expanded===m.name?'':m.name"><Icon :name="expanded===m.name?'up':'down'" size="17"/></button>
      </div>
      <div v-if="expanded===m.name" class="options">
        <p>{{defs[m.name].description}} · v{{defs[m.name].version}}</p>
        <template v-if="dynamic(m)">
          <p>{{hint(m.config)}} Texte in druckbarem ASCII.</p>
          <ModuleFields :m="m"/>
          <button v-if="m.moduleId==='layout'" type="button" class="addphase" @click="editLayout(m.config)"><Icon name="Editor" size="16"/>Kopie im Editor öffnen</button>
        </template>
        <template v-for="f in defs[m.name].fields" :key="f.key">
        <Location v-if="device&&f.type==='location'" :label="f.label" v-model="m.config[f.key]"/>
        <label v-else>{{f.label}}
          <select v-if="f.type==='location'" :value="m.config[f.key].name" @change="pick(m.config,f.key,$event.target.value)"><option v-for="p in places" :key="p[0]">{{p[0]}}</option></select>
          <input v-else-if="f.type==='checkbox'" type="checkbox" v-model="m.config[f.key]">
          <input v-else-if="f.type==='number'" type="number" required :min="f.min" :max="f.max" v-model.number="m.config[f.key]">
          <input v-else type="color" v-model="m.config[f.key]">
        </label>
        </template>
        <div class="module-actions" :class="{separated:dynamic(m)}">
          <button v-if="dynamic(m)" type="button" class="remove" @click="removeCommunity(m.name)">
            <Icon name="trash" size="16"/>Modul entfernen
          </button>
          <div class="flex items-center justify-between gap-2">
            <small>Position {{i+1}}</small>
            <div class="flex gap-2">
              <button type="button" aria-label="Nach oben" :disabled="!i" @click="move(m.name,i-1)"><Icon name="up" size="17"/></button>
              <button type="button" aria-label="Nach unten" :disabled="i===model.modules.length-1" @click="move(m.name,i+1)"><Icon name="down" size="17"/></button>
            </div>
          </div>
        </div>
      </div>
    </article>
    </div>
    <button type="button" class="browse" @click="tab='Marketplace'"><Icon name="Marketplace"/>Module entdecken</button>
  </template>
  <template v-else-if="tab==='Design'">
    <h2>Design</h2><p>{{device?(live?'Displayfarben erscheinen direkt am Gerät. Erst Speichern übernimmt sie dauerhaft.':'Schalte das Gerät frei, um Farben live zu testen.'):'Wähle ein Farbschema oder mische deine eigenen Farben.'}}</p>
    <div class="themes grid grid-cols-4 gap-2"><button type="button" v-for="t in themes" :key="t[0]" @click="theme(t)"><span class="flex"><i v-for="c in t.slice(1)" :key="c" :style="{background:c}"></i></span>{{t[0]}}</button></div>
    <h3>Display</h3><div class="pairs"><label v-for="(label,k) in colorNames" :key="k">{{label}}<input type="color" v-model="model.colors[k]"></label></div>
    <h3>Gehäuse und Ring</h3>
    <p v-if="device">Diese Farben erscheinen nur in der Webansicht. Nach dem Speichern gelten sie für alle Geräte.</p>
    <div class="pairs"><label>Gehäuse<input type="color" v-model="model.body"></label><label>Ring<input type="color" v-model="model.ring"></label></div>
    <h3>Weboberfläche</h3>
    <label>Weboberfläche an IcoDesk anpassen
      <button type="button" class="switch" role="switch" aria-label="Weboberfläche an IcoDesk anpassen" :aria-checked="model.adaptWeb!==false" @click="model.adaptWeb=model.adaptWeb===false"></button>
    </label>
  </template>
  <template v-else>
    <h2>Gerät</h2><p>{{device?'Nur ein neuer Hostname erfordert einen Neustart.':'Geräteprofil und Startverhalten in der Vorschau.'}}</p>
    <div class="deviceform">
      <label>Name<input required maxlength="32" v-model="model.name"></label>
      <label>Hostname<input required maxlength="31" pattern="[a-zA-Z0-9](?:[a-zA-Z0-9\-]*[a-zA-Z0-9])?" v-model="model.hostname"></label>
      <label>Zeitzone<select v-model="model.timezone"><option :value="defaults.timezone">Berlin</option><option value="UTC0">UTC</option></select></label>
      <label>Startmodul<select v-model="model.startModule" @change="choose(model.startModule)"><option v-for="m in active" :key="m.name" :value="m.name">{{defs[m.name].title}}</option></select></label>
      <label>Wechsel (Sek.)<input type="number" min="0" max="86400" required v-model.number="model.rotationSeconds"></label>
      <p>0 deaktiviert den automatischen Wechsel.</p>
    </div>
  </template>
</section>
</main>
<footer class="flex justify-between"><span>{{model.name}} · {{model.hostname}}.local</span><span>{{dirty?'Ungespeicherte Änderungen':device?'Gerätekonfiguration':'Lokal im Browser · Kein Gerätezugriff'}}</span></footer>
</form>
<dialog ref="dialog" @cancel="busy||restartHost?$event.preventDefault():null" @close="if(!dialog.open){clearRetry();pendingPackage=null;prompt.close();pin='';backup=null;unlocking=false}">
  <template v-if="restartHost">
    <h2>Gespeichert</h2>
    <p>Der IcoDesk startet mit dem neuen Hostnamen neu. Öffne anschließend die neue Adresse.</p>
    <a class="primary" :href="'http://'+restartHost+'.local/'">{{restartHost}}.local öffnen</a>
  </template>
  <form v-else @submit.prevent="submitPin">
    <h2>{{unlocking?'Gerät freischalten':backup?'Konfiguration wiederherstellen':'Auf dem Gerät speichern'}}</h2>
    <template v-if="backup">
      <p><strong>{{backup.name}} · {{backup.hostname}}.local</strong></p>
      <p>Startmodul · {{backup.modules.find(m=>m.name===backup.startModule).config.title||native[backup.startModule]?.title}}</p>
      <p>Aktiv · {{backup.modules.filter(m=>m.enabled).map(m=>dynamic(m)?m.config.title:native[m.name].title).join(' → ')}}</p>
      <div class="flex gap-2 my-3"><span v-for="(c,k) in backup.colors" :key="k" :title="colorNames[k]+' '+c" class="rounded-full w-6 h-6 border border-gray-500" :style="{background:c}"></span></div>
      <p>Die Sicherung ersetzt die Geräteeinstellungen. Die WLAN-Zugangsdaten bleiben erhalten.</p>
      <p v-if="dirty" role="alert">Ungespeicherte Änderungen gehen beim Wiederherstellen verloren.</p>
    </template>
    <p v-if="unlocking">{{prompt.hint.value}}</p>
    <p v-else-if="!backup">Die aktuellen Einstellungen werden dauerhaft auf dem IcoDesk gespeichert.</p>
    <p v-if="!unlocking&&(backup||model).hostname!==JSON.parse(saved).hostname">Der neue Hostname erfordert einen Neustart.</p>
    <PinFields v-if="unlocking" ref="pinFields" :disabled="busy||cooldown" @change="pin=$event" @complete="submitPin"/>
    <p v-if="error" role="alert">{{error}}</p>
    <div class="flex justify-between items-center gap-3">
      <button type="button" :disabled="busy" @click="dialog.close()">Abbrechen</button>
      <template v-if="unlocking">
        <small v-if="busy" aria-live="polite">Prüfe Code …</small>
        <button v-else type="button" class="pin-again" @click="prompt.open()">Code erneut anzeigen</button>
      </template>
      <button v-else class="primary" :disabled="busy">{{busy?'Bitte warten …':backup?'Wiederherstellen':'Bestätigen'}}</button>
    </div>
  </form>
</dialog>
<div v-if="message" class="toast" role="status">{{message}}</div>
</div>
</template>
