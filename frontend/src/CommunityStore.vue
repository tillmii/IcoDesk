<script setup>
import {ref} from 'vue'
import {validInterval,time} from './interval.js'
import focus from './community/pomodoro.json'
import breathe from './community/atempause.json'
const emit=defineEmits(['install'])
const picker=ref(),error=ref('')
async function load(){
  const file=picker.value.files[0]
  picker.value.value=''
  if(!file)return
  try{
    if(file.size>4096)throw Error()
    const cfg=JSON.parse(await file.text())
    if(!validInterval(cfg))throw Error()
    emit('install',cfg)
  }catch{error.value='Ungültiges Modul. Wähle eine interval-v1-JSON-Datei bis 4 KiB.'}
}
</script>
<template>
  <div class="store">
    <h3>Community-Module</h3>
    <p>Ein Platz für einen wiederholbaren Timer. Wähle ein Modul und bestätige mit Speichern.</p>
    <div v-for="cfg in [focus,breathe]" :key="cfg.title" class="entry">
      <div><strong>{{cfg.title}}</strong><p>{{cfg.phases.map(p=>p.label+' '+time(p.seconds)).join(' · ')}}</p></div>
      <button type="button" @click="emit('install',cfg)">Hinzufügen</button>
    </div>
    <input ref="picker" hidden type="file" accept=".json,application/json" @change="load">
    <button type="button" @click="picker.click()">Eigenes Modul importieren</button>
    <p v-if="error" role="alert">{{error}}</p>
  </div>
</template>
<style scoped>
.store{border-top:1px solid var(--line);margin-top:22px;padding-top:20px}
.entry{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:8px;margin:16px 0}
p{font-size:13px;margin:4px 0}
button{color:var(--mint);border:1px solid;border-radius:10px;padding:8px 12px;font-size:14px}
[role=alert]{color:#ffafa2}
</style>
