<script setup>
import PinFields from './PinFields.vue'
import {ref} from 'vue'
import {usePinPrompt} from './usePinPrompt.js'
const prompt=usePinPrompt()
const props=defineProps({metrics:Object,dirty:Boolean})
const emit=defineEmits(['busy'])
const picker=ref(),modal=ref(),file=ref(),pin=ref(''),error=ref(''),status=ref(''),progress=ref(0),busy=ref(false),done=ref(false)
async function select(){
  const candidate=picker.value.files[0]
  picker.value.value=''
  if(!candidate)return
  file.value=null
  error.value=''
  try{
    if(!/\.bin$/i.test(candidate.name)||candidate.size<288||candidate.size>props.metrics.slot)
      throw Error('Bitte eine passende firmware.bin bis 1.536 KiB auswählen.')
    const bytes=new Uint8Array(await candidate.arrayBuffer())
    if(bytes[0]!==0xe9||!new TextDecoder().decode(bytes).includes(props.metrics.target))
      throw Error('Die Datei passt nicht zu diesem IcoDesk.')
    file.value=candidate
    modal.value.showModal()
    prompt.open()
  }catch(e){error.value=e.message}
}
function transfer(){
  return new Promise((resolve,reject)=>{
    const req=new XMLHttpRequest()
    const body=new FormData()
    body.append('firmware',file.value,'firmware.bin')
    req.open('POST','/api/firmware')
    req.setRequestHeader('X-IcoDesk-Pin',pin.value)
    req.setRequestHeader('X-Firmware-Size',file.value.size)
    req.timeout=180000
    req.upload.onprogress=e=>{
      if(e.lengthComputable)progress.value=Math.floor(100*e.loaded/e.total)
      if(progress.value===100)status.value='Firmware wird geprüft …'
    }
    req.onerror=req.ontimeout=()=>reject(Error('Verbindung unterbrochen. Prüfe den Gerätestatus vor einem neuen Versuch.'))
    req.onload=()=>{
      if(req.status===200)return resolve()
      reject(Error(({403:'Falsche PIN. Bitte 3 Sekunden warten.',429:'Bitte 3 Sekunden warten.',409:'Kein passender Firmware-Slot.',413:'Dateigröße ungültig.',422:'Firmware ungültig oder unvollständig.'})[req.status]||'Update fehlgeschlagen.'))
    }
    req.send(body)
  })
}
async function install(){
  if(busy.value||props.dirty)return
  const previous=props.metrics.address
  busy.value=true
  emit('busy',true)
  error.value=''
  progress.value=0
  status.value='Firmware wird übertragen …'
  try{
    await transfer()
    status.value='IcoDesk startet neu …'
    done.value=true
    for(let i=0;i<20;i++){
      await new Promise(resolve=>setTimeout(resolve,2000))
      try{
        const res=await fetch('/api/system',{cache:'no-store',signal:AbortSignal.timeout(2500)})
        if(!res.ok)continue
        const current=await res.json()
        if(current.address && current.address!==previous){
          status.value='Firmware '+current.version+' ist aktiv.'
          return
        }
      }catch{}
    }
    status.value='Upload abgeschlossen. Der Start der neuen Firmware konnte noch nicht bestätigt werden.'
  }catch(e){error.value=e.message;status.value=''}
  finally{busy.value=false;pin.value='';emit('busy',false)}
}
function reload(){location.reload()}
</script>
<template>
  <h3>Firmware aktualisieren</h3>
  <p v-if="dirty">Speichere oder verwirf zuerst deine Änderungen.</p>
  <p v-else>Wähle die firmware.bin aus einer vertrauenswürdigen Quelle. Die Einstellungen bleiben erhalten.</p>
  <input hidden ref="picker" type="file" accept=".bin" @change="select">
  <button type="button" class="restore" :disabled="dirty||busy" @click="picker.click()">Firmware auswählen</button>
  <p v-if="error&&!file" role="alert">{{error}}</p>
  <dialog ref="modal" @cancel="busy||done?$event.preventDefault():null" @close="prompt.close();pin=''">
    <h2>Firmware-Update</h2>
    <p v-if="file">{{file.name}} · {{Math.ceil(file.size/1024)}} KiB</p>
    <p v-if="status" role="status">{{status}}</p>
    <button v-if="done&&!busy" class="primary" @click="reload">Seite neu laden</button>
    <template v-else-if="busy">
      <progress :value="progress" max="100" aria-label="Upload"></progress>
      <p>{{progress}} % · Bitte Seite geöffnet lassen und Stromversorgung nicht trennen.</p>
    </template>
    <form v-else @submit.stop.prevent="install">
      <p>Der IcoDesk startet anschließend neu. {{prompt.hint.value}}</p>
      <PinFields @change="pin=$event"/>
      <button type="button" class="pin-again" @click="prompt.open()">Code erneut anzeigen</button>
      <p v-if="error" role="alert">{{error}}</p>
      <div class="flex justify-between gap-3"><button type="button" @click="modal.close()">Abbrechen</button><button class="primary" :disabled="pin.length!==6">Installieren</button></div>
    </form>
  </dialog>
</template>
<style scoped>
.restore{margin-top:12px;border:1px solid var(--mint);color:var(--mint);padding:10px 18px;border-radius:11px}
progress{width:100%;accent-color:var(--mint)}
dialog{overflow-wrap:anywhere}
[role=alert]{color:#ffafa2}
</style>
