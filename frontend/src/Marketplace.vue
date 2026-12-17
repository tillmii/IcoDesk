<script setup>
import {ref,computed,onMounted,nextTick} from 'vue'
import {layouts} from './layouts.js'
import {layoutPackage} from './layout.js'
import {cacheKey,parseCatalog,fetchCatalog,canUpdate,updateInstance} from './online.js'
import {communityKey,fetchCommunity,parseCommunity,unpack,upgrade,identity,categories} from './community.js'
import {validInterval} from './interval.js'
import {bytes,clone} from './editor.js'
import ModuleFace from './ModuleFace.vue'
import ModuleFields from './ModuleFields.vue'
import {packages,extras,dynamic,definition,limit,hint,validInstance} from './marketplace.js'
import {trialEntry} from './trial.js'

const emit=defineEmits(['install','manage','try','edit'])
const props=defineProps(['model','live','dirty'])
const picker=ref(),error=ref(''),detail=ref(),selected=ref(),original=ref(),free=ref(null)
const query=ref(''),category=ref(''),author=ref(''),compatible=ref(false),tab=ref('Entdecken')
const installed=computed(()=>props.model.modules.filter(dynamic))
const full=computed(()=>installed.value.length>=limit)
const online=ref([]),community=ref([]),loading=ref(false),status=ref('')
try{online.value=parseCatalog(localStorage.getItem(cacheKey)||'')}catch{}
try{community.value=parseCommunity(localStorage.getItem(communityKey)||'')}catch{}
async function refresh(){
  if(loading.value)return
  loading.value=true
  const responses=await Promise.allSettled([fetchCommunity(),fetchCatalog()])
  const [a,b]=responses
  if(a.status==='fulfilled')community.value=a.value.list
  if(b.status==='fulfilled')online.value=b.value
  status.value=responses.every(r=>r.status==='fulfilled')?
    (community.value.length+online.value.length)+' Module von GitHub':'GitHub teilweise offline · Lokale und zwischengespeicherte Module'
  try{
    if(a.status==='fulfilled')localStorage.setItem(communityKey,a.value.raw)
    if(b.status==='fulfilled')localStorage.setItem(cacheKey,JSON.stringify({schema:1,modules:b.value}))
  }catch{status.value+=' · Cache nicht verfügbar'}
  loading.value=false
}
onMounted(refresh)
onMounted(async()=>{
  if(!props.live)return
  try{
    const stats=await (await fetch('/api/system',{cache:'no-store'})).json()
    if(stats.fsSize)free.value=Math.floor((stats.fsSize-stats.fsUsed)/1024)
  }catch{ /* Capacity remains available offline. */ }
})
const key=p=>p.config.definition?identity(p.config.definition):p.id
const by=p=>p.manifest?.id.split('/')[0]||p.localAuthor||'tillmii'
const version=p=>p.manifest?.version||p.config.definition?.release||p.config.definition?.version||p.revision||1
const matches=(p,m)=>!!p.config.definition?.local===!!m.config.definition?.local&&definition(m).id===p.id&&(p.id!=='layout'||identity(m.config.definition)===key(p))
const count=p=>installed.value.filter(m=>matches(p,m)).length
const updates=p=>installed.value.filter(m=>canUpdate(m,p)||upgrade(m,p))
const catalog=computed(()=>[...community.value,...layouts,...packages,...extras,...online.value].map(p=>({...p,
  category:({Zeit:categories[0],System:categories[2],Fokus:categories[3],Sport:categories[4]})[p.category]||p.category})))
const updateList=computed(()=>catalog.value.filter(p=>updates(p).length))
const mine=ref([])
try{
  const draft=JSON.parse(localStorage.getItem('icodesk-layout-draft-v1'))
  mine.value.push({...layoutPackage(draft,'Entwurf'),localAuthor:'Lokal',uid:'draft'})
}catch{}
const copies=computed(()=>installed.value.map(m=>{
  const found=m.config.definition?.local?null:catalog.value.find(p=>matches(p,m))
  return {...(found||definition(m)),uid:m.name,title:m.config.title,config:m.config,
    color:found?.color||'#63edc1',category:found?.category||'Eigene',localAuthor:found?by(found):m.config.definition?.release?m.config.definition.author:'Lokal',
    revision:m.revision,manifest:undefined,compatible:true,source:found}
}))
const pool=computed(()=>{
  if(tab.value==='Updates')return updateList.value
  if(tab.value==='Installiert')return copies.value
  if(tab.value==='Meine Module')return [...mine.value,...copies.value.filter(p=>!p.source)]
  return catalog.value
})
const authors=computed(()=>[...new Set(pool.value.map(by))])
const groups=computed(()=>{
  const list=pool.value.filter(p=>(!category.value||p.category===category.value)&&(!author.value||by(p)===author.value)&&
    (!compatible.value||p.compatible!==false)&&
    [p.title,p.description,p.config.title,by(p),...(p.manifest?.tags||[])].join(' ').toLowerCase().includes(query.value.trim().toLowerCase()))
  if(tab.value!=='Entdecken'||query.value||category.value||author.value)return list.length?[{title:'',list}]:[]
  const picks=['tillmii/binary-clock','minimal-clock','tillmii/pixel-pet','pomodoro']
  return [{title:'Empfohlen',list:list.filter(p=>picks.includes(key(p)))},
    {title:'Neu im Marketplace',list:list.filter(p=>p.manifest&&!picks.includes(key(p))).reverse()},
    {title:'Weitere Module',list:list.filter(p=>!p.manifest&&!picks.includes(key(p)))}].filter(g=>g.list.length)
})
function changeTab(name){
  tab.value=name
  query.value=category.value=author.value=''
  compatible.value=false
}
function show(p){
  original.value=p.source||p
  selected.value=clone(p)
  nextTick(()=>detail.value?.showModal())
}
const valid=computed(()=>selected.value?.compatible!==false&&validInstance(trialEntry(selected.value)))
function action(event,p){
  detail.value.close()
  error.value=''
  emit(event,p)
}
function apply(m,p){
  const next=upgrade(m,p)
  if(next)m.config=next.config
  else updateInstance(m,p)
  detail.value.close()
}
async function load(){
  const file=picker.value.files[0]
  picker.value.value=''
  if(!file)return
  try{
    if(file.size>32768)throw Error()
    const cfg=JSON.parse(await file.text())
    let p
    if(cfg?.manifest)p=unpack(cfg)
    else if(cfg?.engine==='layout-v1')p=layoutPackage(cfg)
    else if(file.size<=4096&&validInterval(cfg))p={id:'custom',config:cfg,title:cfg.title,category:'Timer'}
    else throw Error()
    error.value=''
    show({...p,localAuthor:'Import',color:p.color||'#63edc1'})
  }catch{error.value='Ungültiges Modul. Wähle ein Community-Paket, interval-v1 oder layout-v1.'}
}
</script>
<template>
<div class="market">
  <div class="summary">
    <div><strong>{{installed.length}} von {{limit}} Plätzen belegt</strong>
      <div class="slots"><i v-for="i in limit" :key="i" :class="{used:i<=installed.length}"/></div>
    </div>
    <div><small>{{bytes(model)}} B Konfiguration <template v-if="free!==null">· {{free}} KiB frei</template></small>
      <p>{{full?'Entferne ein Modul, um Platz zu schaffen.':dirty?'Zum Übernehmen speichern.':'Mehrfachinstallation möglich'}}</p>
    </div>
    <button type="button" class="link" @click="emit('manage')">Module verwalten →</button>
  </div>
  <div class="sync">
    <span role="status">{{loading?'Lade GitHub-Katalog …':status}}</span>
    <button type="button" class="link" :disabled="loading" @click="refresh"><Icon name="reset" size="15"/>Katalog aktualisieren</button>
  </div>
  <div class="tools tabs">
    <button type="button" v-for="name in ['Entdecken','Installiert','Updates','Meine Module']" :key="name" :aria-pressed="tab===name" @click="changeTab(name)">
      {{name}} <span v-if="name==='Updates'&&updateList.length">{{updateList.length}}</span>
    </button>
    <input ref="picker" hidden type="file" accept=".json,application/json" @change="load">
    <button class="link" type="button" @click="picker.click()">+ Paket importieren</button>
  </div>
  <div class="tools">
    <input type="search" aria-label="Module suchen" placeholder="Name, Autor oder Tag …" v-model="query" @keydown.enter.prevent>
    <select aria-label="Kategorie" v-model="category"><option value="">Alle Kategorien</option><option v-for="c in new Set(pool.map(p=>p.category))" :key="c">{{c}}</option></select>
    <select aria-label="Autor" v-model="author"><option value="">Alle Autoren</option><option v-for="a in authors" :key="a" :value="a">{{a}}</option></select>
    <label><input type="checkbox" v-model="compatible"> Nur kompatible</label>
  </div>
  <p role="alert" v-if="error">{{error}}</p>
  <p v-if="tab==='Meine Module'">Hier findest du den letzten gültigen Editorentwurf und installierte Module außerhalb des Katalogs.</p>
  <p v-if="!groups.length">{{tab==='Updates'?'Keine passenden Updates.':'Keine passenden Module.'}}</p>
  <div v-for="g in groups" :key="g.title">
    <h2 v-if="g.title" class="group-title">{{g.title}}</h2>
    <div class="shelf">
      <article v-for="p in g.list" :key="p.uid||key(p)" :style="{'--tint':p.color}">
        <button type="button" class="sample" :aria-label="'Details zu '+p.title" @click="show(p)">
          <span class="display"><ModuleFace :config="p.config" :timezone="model.timezone" :colors="model.colors"/></span>
          <span v-if="p.compatible===false" class="badge">Ab v{{p.manifest.minFirmware}}</span>
          <span v-else-if="count(p)>1" class="badge">{{count(p)}} × installiert</span>
        </button>
        <div class="info">
          <small>{{p.category}} · v{{version(p)}}</small>
          <h3>{{p.title}}</h3>
          <small class="author">{{by(p)==='Lokal'?'Lokal':'@'+by(p)}}</small>
          <p>{{p.description}}</p>
          <div class="actions">
            <button type="button" @click="show(p)">{{updates(p.source||p).length?'Update verfügbar':'Details'}}</button>
            <button type="button" class="try" :disabled="p.compatible===false" @click="action('try',p)">Ausprobieren</button>
            <span v-if="count(p)" class="installed"><Icon name="check" size="16"/>Installiert</span>
            <button v-else type="button" class="install" :disabled="full||p.compatible===false" @click="action('install',p)">+ Installieren</button>
          </div>
        </div>
      </article>
    </div>
  </div>
  <Teleport to="body">
  <dialog class="market market-detail" ref="detail" aria-labelledby="market-title" @close="selected=null" @keydown.enter.self.prevent>
    <template v-if="selected">
      <div class="detail-head">
        <span class="display" :style="{'--tint':selected.color}"><ModuleFace :config="selected.config" :timezone="model.timezone" :colors="model.colors"/></span>
        <div>
          <small>{{selected.category}}</small>
          <h2 id="market-title">{{selected.title}}</h2>
          <p>{{by(selected)}} · v{{version(selected)}}</p>
          <p>{{selected.compatible===false?'Ab Firmware '+selected.manifest.minFirmware:'✓ Kompatibel'}} · {{bytes(selected.config.definition||selected.config)}} B</p>
          <small v-if="selected.manifest">{{selected.manifest.license}} · {{selected.manifest.tags.join(' · ')}}</small>
        </div>
      </div>
      <p>{{selected.description}}</p><p>{{hint(selected.config)}}</p>
      <details v-if="selected.compatible!==false" @keydown.enter.prevent>
        <summary>Einstellungen für Test und Installation</summary>
        <div class="options"><ModuleFields :m="selected"/></div>
        <p v-if="!valid" role="alert">Prüfe Titel, Werte und ASCII-Texte.</p>
      </details>
      <p v-if="original.manifest">Neu in v{{version(original)}} · {{original.manifest.changes}}</p>
      <div v-if="updates(original).length" class="updates">
        <strong>Update verfügbar</strong>
        <p v-if="original.revision">Ersetzt die Phasen dieser Kopie. Titel und Position bleiben erhalten.</p>
        <div v-for="m in updates(original)" :key="m.name">
          <p v-if="upgrade(m,original)?.reset.length" role="alert">Entfällt oder wird zurückgesetzt: {{upgrade(m,original).reset.join(', ')}}</p>
          <p v-else-if="original.manifest">Alle Einstellungen bleiben erhalten.</p>
          <button type="button" class="link" @click="apply(m,original)">
            {{m.config.title}} · Position {{model.modules.indexOf(m)+1}} · v{{m.config.definition?.release||m.revision}} → v{{version(original)}} übernehmen
          </button>
        </div>
      </div>
      <button v-if="selected.id==='layout'&&valid" type="button" class="link" @click="action('edit',selected.config)"><Icon name="Editor" size="16"/>Kopie im Editor öffnen</button>
      <p>Zum Übernehmen anschließend speichern.</p>
      <div class="actions">
        <button type="button" @click="detail.close()">Schließen</button>
        <button type="button" :disabled="!valid" @click="action('try',selected)">Ausprobieren</button>
        <button type="button" class="install" :disabled="full||!valid" @click="action('install',selected)">{{full?'Alle Plätze belegt':count(selected)?'Weitere Kopie installieren':'Installieren'}}</button>
      </div>
    </template>
  </dialog>
  </Teleport>
</div>
</template>
<style scoped>
.group-title{font-size:20px;margin:28px 0 14px}
.tools select{font-size:14px;max-width:100%}
.tabs{border-bottom:1px solid var(--line);padding-bottom:14px}
.market-detail :deep(input){letter-spacing:normal;text-align:left;margin:0;max-width:60%}
.market-detail .options{margin:12px 0 0}
.market-detail{width:min(540px,94vw);overflow-wrap:anywhere}
.detail-head{display:flex;align-items:center;gap:22px;margin-bottom:20px;flex-wrap:wrap}
.detail-head>div{flex:1;min-width:145px}
.detail-head .display{text-align:center}
details{margin:18px 0;padding:14px 0;border-block:1px solid var(--line)}
summary{cursor:pointer;color:var(--mint)}
.info small.author{color:var(--sub);margin-bottom:10px}
.info{overflow-wrap:anywhere}
.summary,.tools,.actions,.slots{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
.summary{padding:18px 22px;gap:16px 30px;background:var(--panel);border:1px solid var(--line);border-radius:16px}
.summary p{margin:0}.slots{gap:4px;margin-top:8px}.slots i{height:5px;border-radius:4px;flex:1;background:#393e46}.slots .used{background:var(--mint)}
.sync{display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:20px 0 12px;color:var(--sub);font-size:14px}
.updates{border-block:1px solid var(--line);margin:16px 0;padding:14px 0}
.updates button{margin-top:12px}
.tools{margin:0 0 22px;gap:6px}.tools button,.actions button{padding:8px 12px;border-radius:9px;font-size:14px;color:var(--sub)}
.tools input[type=search]{margin-right:10px;width:210px}
.tools button[aria-pressed=true],.actions .install{background:var(--active);color:var(--mint)}
.market .link{margin-left:auto;color:var(--mint);font-size:14px}
.shelf{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(245px,100%),1fr));gap:18px}
article{overflow:hidden;background:var(--panel);display:flex;flex-direction:column}
.sample{position:relative;width:100%;padding:22px;background:radial-gradient(ellipse at 50% 80%,color-mix(in srgb,var(--tint) 21%,#15171c),#101216)}
.display{display:flex;flex-direction:column;justify-content:space-evenly;width:128px;height:160px;background:#0b0e13;border-radius:6px;box-shadow:0 0 0 4px #272c32,0 8px 18px #0006;font:13px monospace}
.display :deep(em),.info small{color:var(--mint);font-style:normal}.display :deep(b){font-size:29px}.display :deep(.range){font-size:20px}
.badge{position:absolute;top:10px;right:10px;padding:4px 9px;border-radius:20px;background:var(--active);color:var(--mint);font-size:12px}
.info{padding:17px;flex:1;display:flex;flex-direction:column}.info p{margin-bottom:20px}.info h3{font-size:19px;font-weight:650}
.installed{display:inline-flex;align-items:center;justify-content:center;gap:6px;color:var(--mint);font-size:14px;font-weight:600}
.info .actions{display:grid;grid-template-columns:auto 1fr;gap:8px}
.info .actions .try{grid-column:1/-1;grid-row:1;border:1px solid color-mix(in srgb,var(--mint) 27%,transparent);color:var(--mint)}
.info .actions button{padding-inline:7px}
.actions{justify-content:space-between;margin-top:auto}.actions button:hover,.tools button:hover,.sample:hover{color:white;background:#2c3540}
dialog p{margin:10px 0}dialog .actions{margin-top:20px}
@media(max-width:760px){.tools input[type=search]{width:100%;max-width:none;margin:0 0 8px}.market .link{margin-left:0}.tools button{padding:6px 8px}}
</style>
