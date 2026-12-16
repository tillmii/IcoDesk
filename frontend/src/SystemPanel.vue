<script setup>
import {expandLayouts} from './layout.js'
import {ref,onMounted,onUnmounted,computed} from 'vue'
import FirmwareUpdate from './FirmwareUpdate.vue'
const updating=ref(false)
import Icon from './Icon.vue'
import {readBackup} from './backup.js'
import defaults from './config.json'
const emit=defineEmits(['restore'])
const fileInput=ref(),restoreError=ref('')
async function restore(){
  const file=fileInput.value.files[0]
  if(!file)return
  fileInput.value.value=''
  restoreError.value=''
  try{emit('restore',await readBackup(file,props.catalog,defaults))}
  catch(err){restoreError.value=err.message}
}
const props=defineProps({live:Boolean,catalog:Array,dirty:Boolean})
const sample={image:1214192,slot:1310720,flash:4194304,fsSize:1441792,fsUsed:16384,heap:245760,free:145200,minimum:80320,largest:71200,uptime:4660,rssi:-54,version:'0.1.0'}
const metrics=ref(props.live?null:sample),stale=ref(false),backupError=ref(''),downloading=ref(false)
let timer,controller,disposed=false
async function refresh(){
  if(updating.value||disposed||document.hidden||controller||!props.live)return
  clearTimeout(timer)
  controller=new AbortController()
  const cancel=setTimeout(()=>controller?.abort(),6000)
  try{
    const res=await fetch('/api/system',{signal:controller.signal,cache:'no-store'})
    if(!res.ok)throw Error()
    const result=await res.json()
    if(!Number.isFinite(result.free)||!result.slot)throw Error()
    metrics.value=result
    stale.value=false
  }catch{stale.value=true}
  finally{
    clearTimeout(cancel)
    controller=null
    if(!disposed)timer=setTimeout(refresh,3000)
  }
}
onMounted(()=>{refresh();document.addEventListener('visibilitychange',refresh)})
onUnmounted(()=>{disposed=true;clearTimeout(timer);controller?.abort();document.removeEventListener('visibilitychange',refresh)})
const kib=n=>(n/1024).toLocaleString('de-DE',{maximumFractionDigits:1})+' KiB'
const uptime=computed(()=>{
  const t=metrics.value.uptime
  return Math.floor(t/86400)+' T '+Math.floor(t/3600%24)+' h '+Math.floor(t/60%60)+' min '+t%60+' s'
})
const bars=computed(()=>{
  const m=metrics.value
  return [['Firmware',m.image,m.slot],['LittleFS',m.fsUsed,m.fsSize],['Interner Heap',m.heap-m.free,m.heap]]
})
async function backup(){
  downloading.value=true
  backupError.value=''
  try{
    const res=await fetch('/api/config',{cache:'no-store',signal:AbortSignal.timeout(10000)})
    if(!res.ok)throw Error()
    const cfg=await expandLayouts(await res.json())
    if(!cfg.version||!cfg.modules?.length)throw Error()
    const url=URL.createObjectURL(new Blob([JSON.stringify(cfg)],{type:'application/json'}))
    const a=document.createElement('a')
    a.href=url
    a.download='icodesk-'+cfg.hostname+'-'+new Date().toISOString().slice(0,10)+'.json'
    a.click()
    setTimeout(()=>URL.revokeObjectURL(url),20000)
  }catch{backupError.value='Download fehlgeschlagen. Prüfe die Verbindung.'}
  finally{downloading.value=false}
}
</script>
<template>
<div class="system">
  <div class="flex items-center justify-between"><h2>System</h2><span class="count" :class="{stale}">{{!live?'Beispieldaten':stale?'Verbindung unterbrochen':metrics?'Live · 3 s':'Lädt …'}}</span></div>
  <p v-if="stale">Werte veraltet. Die Verbindung wird erneut versucht.</p>
  <template v-if="metrics">
    <p>Firmware {{metrics.version}} · {{metrics.flash/1048576}} MiB Flash</p>
    <div v-for="[title,used,total] in bars" :key="title" class="meter">
      <div class="flex justify-between"><strong>{{title}}</strong><span v-if="total">{{kib(total-used)}} frei</span></div>
      <template v-if="total">
        <progress :value="used" :max="total" :aria-label="title" :class="{warn:used/total>=0.9}"></progress>
        <small>{{kib(used)}} von {{kib(total)}} · {{(100*used/total).toLocaleString('de-DE',{maximumFractionDigits:1})}} % belegt</small>
      </template>
      <p v-else>Nicht verfügbar</p>
    </div>
    <dl>
      <dt>Minimal frei seit Start</dt><dd>{{kib(metrics.minimum)}}</dd>
      <dt>Größter freier Block</dt><dd>{{kib(metrics.largest)}}</dd>
      <dt>WLAN-Signal</dt><dd>{{metrics.rssi}} dBm</dd>
      <dt>Betriebszeit</dt><dd>{{uptime}}</dd>
    </dl>
  </template>
  <template v-if="live">
    <h3>Konfiguration sichern</h3>
    <p>Gespeicherte Einstellungen inklusive Wetterstandort, ohne WLAN-Passwort und PIN.</p>
    <button class="primary" type="button" :disabled="downloading" @click="backup"><Icon name="download" size="18"/>JSON herunterladen</button>
    <p role="alert" v-if="backupError">{{backupError}}</p>
    <h3>Konfiguration wiederherstellen</h3>
    <p>Wähle eine Sicherung aus und prüfe sie vor dem Übernehmen.</p>
    <input ref="fileInput" type="file" accept=".json,application/json" hidden @change="restore">
    <button class="restore" type="button" @click="fileInput.click()"><Icon name="reset" size="18"/>JSON auswählen</button>
    <p role="alert" v-if="restoreError">{{restoreError}}</p>
    <FirmwareUpdate v-if="metrics?.target" :metrics="metrics" :dirty="dirty" @busy="updating=$event;if(!$event)refresh()"/>
  </template>
</div>
</template>
<style scoped>
.system{font-size:14px;font-variant-numeric:tabular-nums}
.meter{margin:18px 0}
progress{display:block;width:100%;height:8px;appearance:none;margin:7px 0;border-radius:5px;overflow:hidden;background:#323944;border:0}
progress::-webkit-progress-bar{background:#323944}
progress::-webkit-progress-value{background:var(--bar,var(--mint))}
progress::-moz-progress-bar{background:var(--bar,var(--mint))}
.warn{--bar:#ffc56d}
.stale{color:#ffd385;background:#453921}
small{font-size:12px}
dl{display:grid;grid-template-columns:1fr auto;gap:8px;padding:16px 0;border-block:1px solid var(--line)}
dt{color:var(--sub)}dd{text-align:right}
button{margin-top:12px}
.restore{border:1px solid var(--mint);color:var(--mint);padding:10px 18px;border-radius:11px}
[role=alert]{color:#ffafa2}
</style>
