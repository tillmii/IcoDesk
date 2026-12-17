<script setup>
import {computed,ref} from 'vue'
import {categories,licenses,pack} from './community.js'
import {bytes} from './editor.js'
const props=defineProps(['doc'])
const dialog=ref(),step=ref(1),form=ref({}),error=ref(''),bundle=ref()
function open(){
  step.value=1
  error.value=''
  const d=props.doc
  form.value={author:'',slug:d.id.toLowerCase().replace(/[^a-z0-9-]/g,'-'),name:d.title,
    category:categories[0],version:'1.0.0',license:'MIT',description:'',changes:'Erste Veröffentlichung.',tags:'',color:'#63edc1'}
  dialog.value.showModal()
}
defineExpose({open})
function check(){
  try{
    const {author,slug,tags,...meta}=form.value
    bundle.value=pack({...meta,id:author.toLowerCase()+'/'+slug,tags:tags.split(',').map(s=>s.trim()).filter(Boolean)},props.doc)
    error.value=''
    step.value=2
  }catch(e){error.value=e.message}
}
const json=computed(()=>JSON.stringify(bundle.value))
function download(){
  const url=URL.createObjectURL(new Blob([json.value],{type:'application/json'}))
  const a=document.createElement('a')
  a.href=url
  a.download=form.value.slug+'-'+form.value.version+'.json'
  a.click()
  setTimeout(()=>URL.revokeObjectURL(url),2000)
}
const issue=computed(()=>{
  const m=bundle.value.manifest
  const params=new URLSearchParams({title:'[Marketplace] '+m.id+' v'+m.version,
    body:'Modul: '+m.id+' · '+m.category+' · '+m.license+'\n\nBitte die folgende Zeile durch das vollständige Paket aus dem Editor ersetzen.\n\n```json\nPAKET HIER EINFÜGEN\n```'})
  return 'https://github.com/tillmii/IcoDesk/issues/new?'+params
})
</script>
<template>
<dialog ref="dialog" @keydown.stop aria-labelledby="publish-title">
  <div class="flex items-center justify-between"><small>Schritt {{step}} von 3</small>
    <button aria-label="Schließen" @click="dialog.close()"><Icon name="close"/></button></div>
  <h2 id="publish-title">{{['Modul veröffentlichen','Paket prüfen','Modul teilen'][step-1]}}</h2>
  <form v-if="step===1" @submit.prevent="check">
    <label>Name<input required maxlength="36" v-model.trim="form.name"></label>
    <label>GitHub-Name<input required maxlength="39" placeholder="ohne @" v-model.trim="form.author"></label>
    <label>Modul-ID<input required maxlength="32" pattern="[a-z0-9][a-z0-9\-]*" v-model="form.slug"></label>
    <p>Für Updates dieselbe ID und eine höhere Version verwenden.</p>
    <label>Version<input required v-model="form.version"></label>
    <label>Kategorie<select v-model="form.category"><option v-for="c in categories" :key="c">{{c}}</option></select></label>
    <label>Beschreibung<textarea required maxlength="200" v-model.trim="form.description"/></label>
    <label>Änderungen<textarea required maxlength="300" v-model.trim="form.changes"/></label>
    <label>Tags<input placeholder="Uhr, minimal" v-model="form.tags"></label>
    <label>Lizenz<select v-model="form.license"><option v-for="l in licenses" :key="l">{{l}}</option></select></label>
    <label>Vorschaufarbe<input type="color" v-model="form.color"></label>
    <p role="alert" v-if="error">{{error}}</p>
    <button class="primary">Paket prüfen</button>
  </form>
  <template v-else>
    <p>{{bundle.manifest.id}} · v{{form.version}} · {{form.license}}</p>
    <template v-if="step===2">
      <h3>✓ Layout und Verweise gültig</h3>
      <p>{{bytes(bundle.layout)}} / 8192 Byte · {{doc.layout.length}} / 32 Elemente</p>
      <p>{{doc.settings?.length||0}} / 12 Einstellungen · {{Object.keys(doc.state||{}).length}} / 16 Variablen</p>
      <p>Das Paket enthält alle Texte und Standardwerte. Prüfe vor dem Teilen persönliche Angaben und die Lizenz.</p>
      <button class="primary" @click="step=3">Weiter</button>
    </template>
    <template v-else>
      <button class="primary" @click="download">Paket herunterladen</button>
      <p>Teile die JSON-Datei privat oder kopiere den Pakettext in die markierte Zeile im GitHub-Issue. Erst das Absenden macht ihn öffentlich. Die Freigabe erfolgt nach Prüfung.</p>
      <textarea readonly aria-label="Pakettext" :value="json" @focus="$event.target.select()" @click="$event.target.select()"/>
      <a :href="issue" target="_blank" rel="noopener noreferrer">Bei GitHub einreichen ↗</a>
    </template>
    <button @click="step--">Zurück</button>
  </template>
</dialog>
</template>
<style scoped>
dialog{width:min(490px,94vw);overflow-wrap:anywhere}
dialog input{margin:0;max-width:60%;letter-spacing:normal;text-align:left}
textarea{background:#101419;border:1px solid var(--line);border-radius:8px;color:inherit;padding:8px;width:60%;resize:vertical}
textarea[readonly]{width:100%;margin:12px 0}
a{display:block;color:var(--mint);margin-bottom:14px}
p{margin:12px 0}
button.primary{margin-right:8px}
</style>
