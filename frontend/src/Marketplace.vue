<script setup>
import {layouts} from './layouts.js'
import {layoutPackage} from './layout.js'
import {cacheKey,parseCatalog,fetchCatalog,canUpdate,updateInstance} from './online.js'
import {ref,computed,onMounted} from 'vue'
import {validInterval,time} from './interval.js'
import ModuleFace from './ModuleFace.vue'
import {packages,dynamic,definition,limit,hint} from './marketplace.js'
const emit=defineEmits(['install','manage','try','edit'])
const picker=ref(),error=ref('')
async function load(){
  const file=picker.value.files[0]
  picker.value.value=''
  if(!file)return
  try{
    if(file.size>32768)throw Error()
    const cfg=JSON.parse(await file.text())
    if(cfg?.engine==='layout-v1'){
      selected.value=layoutPackage(cfg)
      error.value=''
      detail.value.showModal()
      return
    }
    if(file.size>4096||!validInterval(cfg))throw Error()
    add({id:'custom',config:cfg})
  }catch{error.value='Ungültiges Modul. Wähle interval-v1 bis 4 KiB oder layout-v1 bis 8 KiB.'}
}
const props=defineProps(['model','live','dirty'])
const query=ref(''),category=ref('Alle'),detail=ref(),selected=ref(),free=ref(null)
const installed=computed(()=>props.model.modules.filter(dynamic))
const count=p=>installed.value.filter(m=>definition(m).id===p.id&&(p.id!=='layout'||m.config.definition.id===p.config.definition.id)).length
const full=computed(()=>installed.value.length>=limit)
const online=ref([]),loading=ref(false),status=ref('')
try{online.value=parseCatalog(localStorage.getItem(cacheKey)||'')}catch{}
async function refresh(){
  if(loading.value)return
  loading.value=true
  try{
    const list=await fetchCatalog()
    online.value=list
    status.value=list.length+' Vorlagen von GitHub'
    try{localStorage.setItem(cacheKey,JSON.stringify({schema:1,modules:list}))}
    catch{status.value+=' · Cache nicht verfügbar'}
  }catch{
    status.value=online.value.length?'Abruf fehlgeschlagen · Letzter gültiger Katalog':'Abruf fehlgeschlagen · Lokaler Katalog'
  }finally{loading.value=false}
}
onMounted(refresh)
const updates=p=>installed.value.filter(m=>canUpdate(m,p))
const categories=['Alle','Layout','GitHub',...new Set([...packages,...layouts].map(p=>p.category)),'Installiert','Updates']
function apply(m,p){
  updateInstance(m,p)
  detail.value.close()
}

const results=computed(()=>[...layouts,...packages,...online.value].filter(p=>
  (category.value==='Alle'||(category.value==='Layout'&&p.id==='layout')||(category.value==='GitHub'&&p.revision)||(category.value==='Updates'&&updates(p).length)||category.value===p.category||(category.value==='Installiert'&&count(p)))&&
  [p.title,p.description,p.config.title].join(' ').toLowerCase().includes(query.value.trim().toLowerCase())))
const size=obj=>new TextEncoder().encode(JSON.stringify(obj)).length
onMounted(async()=>{
  if(!props.live)return
  try{
    const stats=await (await fetch('/api/system',{cache:'no-store'})).json()
    if(stats.fsSize)free.value=Math.floor((stats.fsSize-stats.fsUsed)/1024)
  }catch{ /* Capacity remains available offline. */ }
})
function add(pkg){
  detail.value.close()
  error.value=''
  emit('install',pkg)
}
</script>
<template>
<div class="market">
  <div class="summary">
    <div><strong>{{installed.length}} von {{limit}} Plätzen belegt</strong>
      <div class="slots"><i v-for="i in limit" :key="i" :class="{used:i<=installed.length}"/></div>
    </div>
    <div><small>{{size(model)}} B Konfiguration <template v-if="free!==null">· {{free}} KiB frei</template></small>
      <p>{{full?'Entferne ein Modul, um Platz zu schaffen.':dirty?'Zum Übernehmen speichern.':'Mehrfachinstallation möglich'}}</p>
    </div>
    <button type="button" class="link" @click="emit('manage')">Module verwalten →</button>
  </div>
  <div class="sync">
    <span role="status">{{loading?'Lade GitHub-Katalog …':status}}</span>
    <button type="button" class="link" :disabled="loading" @click="refresh"><Icon name="reset" size="15"/>Katalog aktualisieren</button>
  </div>
  <div class="tools">
    <input type="search" aria-label="Module suchen" placeholder="Module suchen …" v-model="query" @keydown.enter.prevent>
    <button type="button" v-for="c in categories" :key="c" :aria-pressed="category===c" @click="category=c">{{c}}</button>
    <input ref="picker" hidden type="file" accept=".json,application/json" @change="load">
    <button class="link" type="button" @click="picker.click()">+ JSON importieren</button>
  </div>
  <p role="alert" v-if="error">{{error}}</p>
  <p v-if="!results.length">Keine passenden Katalogmodule. Eigene Timer findest du unter „Module“.</p>
  <div class="shelf">
    <article v-for="p in results" :key="p.config.definition?.id||p.id" :style="{'--tint':p.color}">
      <button type="button" class="sample" :aria-label="'Details zu '+p.title" @click="selected=p; detail.showModal()">
        <span class="display"><ModuleFace :config="p.config" :timezone="model.timezone"/></span>
        <span v-if="count(p)" class="badge">{{count(p)}} × installiert</span>
      </button>
      <div class="info">
        <small>{{p.category}}<template v-if="p.id==='layout'"> · Layout</template><template v-if="p.revision"> · GitHub · v{{p.revision}}</template></small><h3>{{p.title}}</h3>
        <p>{{p.description}}</p>
        <div class="actions">
          <button type="button" @click="selected=p; detail.showModal()">{{updates(p).length?'Update verfügbar':'Details'}}</button>
          <button type="button" class="try" :aria-label="p.title+' ausprobieren'" @click="emit('try',p)">Ausprobieren</button>
          <button type="button" class="install" :aria-label="p.title+' installieren'" :disabled="full" @click="add(p)">{{count(p)?'+ Weitere':'+ Installieren'}}</button>
        </div>
      </div>
    </article>
  </div>
  <dialog ref="detail" aria-labelledby="market-title">
    <template v-if="selected">
      <small>{{selected.revision?'GitHub':'IcoDesk'}} · {{selected.category}} · v{{selected.config.definition?.version||selected.revision||1}}</small>
      <h2 id="market-title">{{selected.title}}</h2>
      <p>{{selected.description}}</p><p>{{hint(selected.config)}}</p>
      <p v-if="selected.config.phases">{{selected.config.phases.map(p=>p.label+' '+time(p.seconds)).join(' · ')}}</p>
      <p>{{selected.config.engine}} · {{size(selected.config)}} B Voreinstellungen</p>
      <div v-if="updates(selected).length" class="updates">
        <strong>Update verfügbar</strong>
        <p>Ersetzt alle Phasen dieser Kopie. Titel und Position bleiben erhalten. Zum Übernehmen speichern.</p>
        <button type="button" class="link" v-for="m in updates(selected)" :key="m.name" @click="apply(m,selected)">
          {{m.config.title}} · Position {{model.modules.indexOf(m)+1}} · v{{m.revision}} → v{{selected.revision}} übernehmen
        </button>
      </div>
      <button v-if="selected.id==='layout'" type="button" class="link" @click="detail.close();emit('edit',selected.config)"><Icon name="Editor" size="16"/>Kopie im Editor öffnen</button>
      <p>Nach dem Hinzufügen unter „Module“ anpassen und speichern.</p>
      <div class="actions">
        <button type="button" @click="detail.close()">Schließen</button>
        <button type="button" @click="detail.close();emit('try',selected)">Ausprobieren</button>
        <button type="button" class="install" :disabled="full" @click="add(selected)">{{full?'Alle Plätze belegt':count(selected)?'Weitere installieren':'Installieren'}}</button>
      </div>
    </template>
  </dialog>
</div>
</template>
<style scoped>
.summary,.tools,.actions,.slots{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
.summary{padding:18px 22px;gap:16px 30px;background:var(--panel);border:1px solid var(--line);border-radius:16px}
.summary p{margin:0}.slots{gap:4px;margin-top:8px}.slots i{height:5px;border-radius:4px;flex:1;background:#393e46}.slots .used{background:var(--mint)}
.sync{display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:20px 0 12px;color:var(--sub);font-size:14px}
.updates{border-block:1px solid var(--line);margin:16px 0;padding:14px 0}
.updates button{margin-top:12px}
.tools{margin:0 0 22px;gap:6px}.tools button,.actions button{padding:8px 12px;border-radius:9px;font-size:14px;color:var(--sub)}
.tools input{margin-right:10px;width:210px}
.tools button[aria-pressed=true],.actions .install{background:var(--active);color:var(--mint)}
.market .link{margin-left:auto;color:var(--mint);font-size:14px}
.shelf{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(245px,100%),1fr));gap:18px}
article{overflow:hidden;background:var(--panel);display:flex;flex-direction:column}
.sample{position:relative;width:100%;padding:22px;background:radial-gradient(ellipse at 50% 80%,color-mix(in srgb,var(--tint) 21%,#15171c),#101216)}
.display{display:flex;flex-direction:column;justify-content:space-evenly;width:128px;height:160px;background:#0b0e13;border-radius:6px;box-shadow:0 0 0 4px #272c32,0 8px 18px #0006;font:13px monospace}
.display :deep(em),.info small{color:var(--tint);font-style:normal}.display :deep(b){font-size:29px}.display :deep(.range){font-size:20px}
.badge{position:absolute;top:10px;right:10px;padding:4px 9px;border-radius:20px;background:var(--active);color:var(--mint);font-size:12px}
.info{padding:17px;flex:1;display:flex;flex-direction:column}.info p{margin-bottom:20px}.info h3{font-size:19px;font-weight:650}
.info .actions{display:grid;grid-template-columns:auto 1fr;gap:8px}
.info .actions .try{grid-column:1/-1;grid-row:1;border:1px solid color-mix(in srgb,var(--mint) 27%,transparent);color:var(--mint)}
.info .actions button{padding-inline:7px}
.actions{justify-content:space-between;margin-top:auto}.actions button:hover,.tools button:hover,.sample:hover{color:white;background:#2c3540}
dialog .actions{margin-top:20px}
@media(max-width:760px){.tools input{width:100%;max-width:none;margin:0 0 8px}.market .link{margin-left:0}.tools button{padding:6px 8px}}
</style>
