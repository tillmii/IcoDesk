<script setup>
import Publish from './Publish.vue'
import {privateCopy,unpack} from './community.js'
import {computed,ref,watch,onUnmounted} from 'vue'
import LayoutFace from './LayoutFace.vue'
import EditorLogic from './EditorLogic.vue'
import {layouts} from './layouts.js'
import {validLayout,layoutPackage,runEvent} from './layout.js'
import {types,clone,makeElement,moveElement,resizeElement,dragLayer,reorderLayer,blank,bindings,bytes,history,problem} from './editor.js'

const props=defineProps(['active','model','full','device','connected','ready','status'])
const emit=defineEmits(['preview','install','tap','retry'])
const publisher=ref()
const storageKey='icodesk-layout-draft-v1'
function initial(){
  try{
    const saved=JSON.parse(localStorage.getItem(storageKey))
    if(validLayout(saved))return privateCopy(saved)
  }catch{}
  return privateCopy(layouts[0].config.definition)
}
const doc=ref(initial()),selection=ref(-1),mode=ref('Element'),board=ref(),picker=ref()
const grid=ref(true),snap=ref(false),now=ref(Date.now()),state=ref({}),error=ref(''),saved=ref('')
const stack=history(doc.value),canUndo=ref(false),canRedo=ref(false)
const layers=computed(()=>doc.value.layout),el=computed(()=>layers.value[selection.value])
const sources=computed(()=>bindings(doc.value))
const warning=computed(()=>problem(doc.value))
const config=computed(()=>({definition:doc.value,values:Object.fromEntries((doc.value.settings||[]).map(f=>[f.key,f.default]))}))
const fields=computed(()=>{
  const t=el.value?.type
  const keys=['x','y']
  if(t==='line')keys.push('x2','y2')
  if(['rect','progress'].includes(t))keys.push('width','height')
  if(['circle','ring'].includes(t))keys.push('radius')
  if(['text','number'].includes(t))keys.push('size')
  if(t==='number')keys.push('decimals')
  return keys
})
const limits={x:['X',0,127],y:['Y',0,159],x2:['Ende X',0,127],y2:['Ende Y',0,159],
  width:['Breite',1,128],height:['Höhe',1,160],radius:['Radius',1,64],size:['Größe',1,5],decimals:['Dezimalen',0,3]}
const colors={foreground:'Text',background:'Hintergrund',accent:'Akzent',danger:'Warnung'}
const isToken=v=>typeof v==='string'&&v.startsWith('{{')&&v.endsWith('}}')&&Object.hasOwn(sources.value,v.slice(2,-2))
const token=k=>'{{'+k+'}}'
const ghost=ref(null),list=ref(),drop=ref(-1)
const draft=()=>layoutPackage(privateCopy(doc.value))
let drag,clock,lastPreview
function syncPreview(){
  if(!props.active||!props.device||drag)return
  const snapshot=JSON.stringify(doc.value)
  if(snapshot===lastPreview)return
  lastPreview=snapshot
  if(!warning.value)emit('preview',draft())
  else if(!layers.value.length)emit('preview',null)
}
watch(()=>props.active,on=>{
  clearInterval(clock)
  lastPreview=undefined
  if(on){syncPreview();now.value=Date.now();clock=setInterval(()=>now.value=Date.now(),1000)}
},{immediate:true})
onUnmounted(()=>clearInterval(clock))
function commit(){
  if(drag)return
  syncPreview()
  stack.record(doc.value)
  canUndo.value=stack.undo
  canRedo.value=stack.redo
  if(warning.value){saved.value='Entwurf unvollständig';return}
  try{localStorage.setItem(storageKey,JSON.stringify(doc.value));saved.value='Im Browser gesichert'}
  catch{saved.value='Nur in diesem Tab'}
}
watch(doc,()=>{if(!drag){state.value={};commit()}},{deep:true})
function step(redo){
  if(drag)return
  doc.value=stack.step(redo)
  selection.value=Math.min(Math.max(0,selection.value),layers.value.length-1)
  error.value=''
}
function open(d){
  doc.value=privateCopy(d)
  selection.value=-1
  mode.value='Modul'
  error.value=''
}
defineExpose({open})
function template(e){
  const value=e.target.value
  if(value==='blank')open(blank())
  else if(value!=='')open(layouts[Number(value)].config.definition)
  e.target.value=''
}
async function load(e){
  const file=e.target.files[0]
  e.target.value=''
  if(!file)return
  try{
    if(file.size>32768)throw Error()
    const data=JSON.parse(await file.text())
    const d=data.manifest?unpack(data).config.definition:data
    if(!validLayout(d))throw Error()
    open(d)
  }catch{error.value='Datei nicht geladen. Wähle eine gültige layout-v1-JSON-Datei.'}
}
function download(){
  const url=URL.createObjectURL(new Blob([JSON.stringify(doc.value,null,2)],{type:'application/json'}))
  const a=document.createElement('a')
  a.href=url
  a.download=doc.value.id.replace(/[^a-z0-9_-]/gi,'-')+'.json'
  a.click()
  setTimeout(()=>URL.revokeObjectURL(url),2000)
}
function select(i){
  selection.value=i
  mode.value='Element'
}
function insert(e){
  if(layers.value.length>=32)return
  layers.value.push(e)
  select(layers.value.length-1)
}
function remove(){
  if(!el.value)return
  layers.value.splice(selection.value,1)
  select(Math.min(selection.value,layers.value.length-1))
}
function reorder(offset){
  const i=selection.value
  select(reorderLayer(layers.value,i,i+offset))
}
function point(e){
  const r=board.value.getBoundingClientRect()
  return {x:(e.clientX-r.left)*128/r.width,y:(e.clientY-r.top)*160/r.height}
}
function start(e,type){
  if(!e.isPrimary||e.button!==0||drag)return
  const grip=e.target?.closest('[data-handle]')?.dataset
  if(grip)board.value.focus({preventScroll:true})
  else if(!type){
    const groups=document.elementsFromPoint(e.clientX,e.clientY)
      .map(node=>node.closest('[data-layer]')).filter(node=>node&&board.value.contains(node))
    const index=dragLayer(groups.map(node=>Number(node.dataset.layer)),selection.value)
    if(index<0){selection.value=-1;return}
    select(index)
    board.value.focus({preventScroll:true})
  }
  e.currentTarget.setPointerCapture(e.pointerId)
  drag={id:e.pointerId,type,index:selection.value,original:el.value&&clone(el.value),start:point(e),
    handle:grip?.handle,width:Number(grip?.width)}
}
function startLayer(e,i){
  if(!e.isPrimary||e.button!==0||drag)return
  select(i)
  list.value.setPointerCapture(e.pointerId)
  drag={id:e.pointerId,layer:i}
}
function moveLayer(e){
  const box=list.value.getBoundingClientRect()
  const horizontal=getComputedStyle(list.value).display==='flex'
  const pos=horizontal?e.clientX:e.clientY
  const start=horizontal?box.left:box.top,end=horizontal?box.right:box.bottom
  const scroll=pos<start+20?-14:pos>end-20?14:0
  list.value[horizontal?'scrollLeft':'scrollTop']+=scroll
  const rows=Array.from(list.value.children)
  const target=rows.findIndex(row=>pos<(horizontal?row.getBoundingClientRect().right:row.getBoundingClientRect().bottom))
  drop.value=target<0?rows.length-1:target
}
function round(n){return snap.value?Math.round(n/8)*8:Math.round(n)}
function move(e){
  if(!drag||drag.id!==e.pointerId)return
  if(drag.layer!==undefined)return moveLayer(e)
  if(drag.type){
    ghost.value={type:drag.type,x:e.clientX,y:e.clientY}
    return
  }
  const p=point(e),a=drag.original
  if(!drag.moved&&Math.hypot(p.x-drag.start.x,p.y-drag.start.y)<0.4)return
  drag.moved=true
  const dx=p.x-drag.start.x,dy=p.y-drag.start.y
  layers.value[drag.index]=drag.handle?resizeElement(a,drag.handle,dx,dy,drag.width,snap.value):
    moveElement(a,round(a.x+dx),round(a.y+dy))
}
function finish(e,cancel=false){
  if(!drag||drag.id!==e.pointerId)return
  if(drag.layer!==undefined){
    const from=drag.layer,to=drop.value
    drag=null
    drop.value=-1
    if(!cancel&&to>=0&&from!==to)select(reorderLayer(layers.value,from,to))
    return
  }
  const {type,start,original,index,moved}=drag,p=point(e)
  drag=null
  ghost.value=null
  if(cancel){if(!type)layers.value[index]=original;return}
  if(type){
    if(p.x>=0&&p.x<128&&p.y>=0&&p.y<160){
      const shape=makeElement(type,p.x,p.y)
      insert(moveElement(shape,round(shape.x),round(shape.y)))
    }
    else if(Math.hypot(p.x-start.x,p.y-start.y)<4)insert(makeElement(type))
  }
  if(!type&&moved)commit()
}
function simulateClick(){
  runEvent(config.value,state.value,'onClick',props.model.timezone)
  if(props.device&&props.ready)emit('tap')
}
function keypress(e){
  if(drag)return
  if((e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='z'&&!e.target.matches('input,select')){
    e.preventDefault();step(e.shiftKey);return
  }
  if(e.target!==board.value||!el.value)return
  if(e.key==='Delete'||e.key==='Backspace'){e.preventDefault();remove();return}
  const delta={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}[e.key]
  if(!delta)return
  e.preventDefault()
  const a=el.value,n=e.shiftKey?8:1
  layers.value[selection.value]=moveElement(a,a.x+delta[0]*n,a.y+delta[1]*n)
}
</script>

<template>
<div class="wrap studio" @keydown="keypress" @pointermove="move" @pointerup="finish" @pointercancel="finish($event,true)">
  <Publish ref="publisher" :doc="doc"/>
  <div v-if="ghost" class="ghost" :style="{left:ghost.x+'px',top:ghost.y+'px'}"><Icon :name="ghost.type" size="16"/>{{types[ghost.type]}}</div>
  <div class="heading bar">
    <h1>Moduleditor</h1>
    <div class="bar">
      <button title="Rückgängig" aria-label="Rückgängig" :disabled="!canUndo" @click="step(false)"><Icon name="reset" size="17"/></button>
      <button title="Wiederholen" aria-label="Wiederholen" :disabled="!canRedo" @click="step(true)"><Icon name="redo" size="17"/></button>
      <button :disabled="!!warning" @click="publisher.open()">Veröffentlichen</button>
      <button :disabled="!!warning" @click="download"><Icon name="download" size="16"/>Exportieren</button>
      <button class="primary" :disabled="!!warning||full" @click="emit('install',draft())">Installieren</button>
    </div>
  </div>
  <div class="tools bar">
    <select aria-label="Vorlage öffnen" @change="template">
      <option value="">Vorlage öffnen …</option><option value="blank">Neues leeres Modul</option>
      <option v-for="(p,i) in layouts" :key="i" :value="i">{{p.title}}</option>
    </select>
    <button @click="picker.click()">JSON importieren</button>
    <input hidden ref="picker" type="file" accept=".json,application/json" @change="load">
    <small>{{saved}} · {{bytes(doc)}} / 8192 B</small>
  </div>
  <p v-if="error" role="alert">{{error}} <button @click="error=''">OK</button></p>
  <p v-if="warning" role="status">{{warning}}</p>
  <p v-if="full">Alle Plätze sind belegt. Vorschau und Exportieren bleiben möglich.</p>
  <div class="workbench">
    <section class="library">
      <h3>Elemente</h3>
      <div class="kit">
        <button v-for="(label,t) in types" :key="t" :disabled="layers.length>=32" :aria-label="label+' hinzufügen'"
          @pointerdown="start($event,t)" @click="!$event.detail&&insert(makeElement(t))">
          <Icon :name="t" size="18"/>{{label}}
        </button>
      </div>
      <h3>Ebenen <small>{{layers.length}} / 32</small></h3>
      <div class="layers" ref="list">
        <button v-for="(e,i) in layers" :key="i" :aria-pressed="selection===i" :class="{before:drop===i&&i<selection,after:drop===i&&i>selection}"
          @pointerdown="$event.pointerType==='mouse'&&startLayer($event,i)" @click="select(i)">
          <span class="grip" title="Ebene verschieben" @pointerdown.prevent="startLayer($event,i)"><Icon name="drag" size="17"/></span>
          <Icon :name="e.type" size="16"/><span>{{i+1}} · {{e.value??types[e.type]}}</span>
        </button>
      </div>
    </section>
    <section class="workspace">
      <div class="bar"><strong>{{doc.title}}</strong><small><Icon name="eye" size="15"/> {{device&&ready?'Gerät verbunden':'Vorschau'}} · 128 × 160 px</small></div>
      <div class="mat">
        <div class="board" ref="board" tabindex="0" role="group" aria-label="Zeichenfläche, mit Pfeiltasten verschieben" :class="{gridOn:grid}" @pointerdown="start($event)">
          <LayoutFace v-if="active" :config="config" :colors="model.colors" :selection="selection" :timezone="model.timezone" :state="state" :now="now"/>
        </div>
      </div>
      <div class="bar switches">
        <label><input type="checkbox" v-model="grid">Raster</label>
        <label><input type="checkbox" v-model="snap">Einrasten</label>
        <button v-if="doc.actions?.onClick?.length" :disabled="!!warning" @click="simulateClick">Klick simulieren</button>
      </div>
      <p v-if="device&&layers.length&&(!connected||status)" role="status">{{status||'Gerätevorschau gesperrt'}}
        <button @click="emit('retry')">{{connected?'Erneut verbinden':'Freischalten'}}</button>
      </p>
      <p v-else-if="device&&layers.length&&!ready">Verbinde mit dem Gerät …</p>
      <p v-else>Zum Skalieren an den Griffen ziehen · Pfeiltasten für 1 px, mit Umschalt für 8 px. {{device?'Übertragung nach dem Loslassen.':'Vorschau mit Beispieldaten.'}}</p>
    </section>
    <section class="inspector">
      <div class="tabs bar">
        <button v-for="label in ['Element','Modul','Logik']" :key="label" :aria-pressed="mode===label" @click="mode=label">{{label}}</button>
      </div>
      <template v-if="mode==='Modul'">
        <label>Titel<input maxlength="18" v-model="doc.title"></label>
        <label>Kennung<input maxlength="32" v-model="doc.id"></label>
        <label>Version<input type="number" min="1" max="65535" v-model.number="doc.version"></label>
        <label>Autor<input maxlength="48" v-model="doc.author"></label>
        <p>Der Entwurf ist unabhängig von installierten Modulen. Über „Installieren“ kannst du deine Kopie vor dem Hinzufügen personalisieren. Über „Speichern“ übernimmst du sie.</p>
      </template>
      <EditorLogic v-else-if="mode==='Logik'" :doc="doc"/>
      <p v-else-if="!el">Wähle ein Element auf dem Display oder in der Ebenenliste.</p>
      <template v-else>
        <div class="bar layerhead">
          <strong>{{types[el.type]}}</strong>
          <div class="bar">
            <button title="Nach hinten" aria-label="Nach hinten" :disabled="selection===0" @click="reorder(-1)"><Icon name="up" size="16"/></button>
            <button title="Nach vorne" aria-label="Nach vorne" :disabled="selection===layers.length-1" @click="reorder(1)"><Icon name="down" size="16"/></button>
            <button title="Duplizieren" aria-label="Duplizieren" :disabled="layers.length>=32" @click="insert(moveElement(el,el.x+4,el.y+4))"><Icon name="copy" size="16"/></button>
            <button class="danger" title="Entfernen" aria-label="Element entfernen" @click="remove"><Icon name="trash" size="16"/></button>
          </div>
        </div>
        <div class="dimensions">
          <label v-for="key in fields" :key="key">{{limits[key][0]}}
            <input type="number" v-model.number="el[key]" :placeholder="key==='size'?'1':'0'" :min="limits[key][1]" :max="limits[key][2]">
          </label>
        </div>
        <label v-if="['line','ring','progress'].includes(el.type)||(['rect','circle'].includes(el.type)&&!el.fill)">Linienstärke
          <input type="number" min="1" max="9" step="2" :value="el.stroke||(el.type==='ring'?5:1)"
            @input="$event.target.validity.valid&&$event.target.value&&(el.stroke=$event.target.valueAsNumber)"
            @change="$event.target.value=el.stroke||(el.type==='ring'?5:1)" title="1, 3, 5, 7 oder 9 Pixel">
        </label>
        <label v-if="['text','number'].includes(el.type)">Ausrichtung
          <select :value="el.align||'left'" @change="el.align=$event.target.value"><option value="left">Links</option><option value="center">Mitte</option><option value="right">Rechts</option></select>
        </label>
        <template v-for="k in ['value','max']" :key="k">
          <template v-if="k in el">
            <label>{{k==='max'?'Maximum':'Inhalt'}}
              <select :value="isToken(el[k])?el[k]:''" @change="el[k]=$event.target.value||(k==='max'?100:el.type==='text'?'Text':0)">
                <option value="">Eigener Wert</option><option v-for="(v,key) in sources" :key="key" :value="token(key)">{{v}}</option>
              </select>
            </label>
            <input class="literal" v-if="!isToken(el[k])" :aria-label="k==='max'?'Maximalwert':'Eigener Wert'" maxlength="64" v-model="el[k]">
          </template>
        </template>
        <label>Farbe
          <select :value="el.color?.startsWith('#')?'custom':el.color||'foreground'" @change="el.color=$event.target.value==='custom'?'#63edc1':$event.target.value">
            <option v-for="(label,k) in colors" :key="k" :value="k">{{label}}</option>
            <option v-for="f in doc.settings?.filter(f=>f.type==='color')" :key="f.key" :value="token('settings.'+f.key)">{{f.label}}</option>
            <option value="custom">Eigene Farbe</option>
          </select>
          <input v-if="el.color?.startsWith('#')" type="color" aria-label="Eigene Farbe" v-model="el.color">
        </label>
        <label v-if="['circle','rect'].includes(el.type)">Füllung<input type="checkbox" v-model="el.fill"></label>
        <label v-if="el.type==='progress'">Vertikal<input type="checkbox" v-model="el.vertical"></label>
        <label>Sichtbarkeit<select :value="el.visible??true" @change="el.visible=$event.target.value==='true'?true:$event.target.value==='false'?false:$event.target.value">
          <option value="true">Immer</option><option value="false">Ausgeblendet</option>
          <option v-for="(label,k) in sources" :key="k" :value="token(k)">{{label}}</option>
        </select></label>
        <p>Texte in druckbarem ASCII. Spätere Ebenen liegen vorne.</p>
      </template>
    </section>
  </div>
</div>
</template>
<style>
.studio{padding-bottom:32px}
.studio .ghost{position:fixed;z-index:10;pointer-events:none;transform:translate(12px,-110%);background:var(--active);color:var(--mint);border:1px solid var(--rim);padding:8px 12px;border-radius:10px;font-size:13px;display:flex;align-items:center;gap:6px}
.studio .bar,.studio .inline{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.studio .heading,.studio .workspace>.bar:first-child,.studio .layerhead{justify-content:space-between}
.studio button:not(.primary){padding:9px 12px;font-size:14px;border:1px solid var(--line);border-radius:10px;background:#1c2027}
.studio button:not(.primary):enabled:hover{border-color:#54616b;background:#242a33}
.studio button[aria-pressed=true]{color:var(--mint);background:var(--active);border-color:var(--rim)}
.studio button.danger{color:#ffaaa3}
.studio .tools{margin:0 0 16px}
.studio .tools small{margin-left:auto}
.studio select,.studio input{font-size:14px}
.studio .workbench{display:grid;grid-template-columns:235px minmax(0,1fr) 315px;gap:16px;align-items:start}
.studio section{padding:18px;border-radius:18px}
.studio h3{display:flex;justify-content:space-between;align-items:center;margin:20px 0 12px}
.studio h3:first-child{margin-top:0}
.studio .kit{display:grid;grid-template-columns:1fr 1fr;gap:6px}
.studio .kit button{min-width:0;flex-direction:column;gap:5px;font-size:13px;touch-action:none;cursor:grab;user-select:none}
.studio .kit button:active{cursor:grabbing}
.studio .kit svg{color:var(--mint)}
.studio .layers{display:grid;gap:4px;max-height:275px;overflow:auto}
.studio .layers button{min-width:0;justify-content:flex-start;font-size:13px;padding:8px}
.studio .layers svg{flex:none}
.studio .layers .grip{display:flex;flex:none;align-items:center;padding:9px 5px;margin:-8px 0 -8px -8px;cursor:grab;touch-action:none;color:var(--sub)}
.studio .layers .before{box-shadow:inset 0 3px var(--mint)}
.studio .layers .after{box-shadow:inset 0 -3px var(--mint)}
.studio .workspace small{display:flex;align-items:center;gap:6px;flex-shrink:0}
.studio .layers span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.studio .workspace{position:sticky;top:14px;background:radial-gradient(#30353d88 1px,transparent 1px) 0 0/18px 18px,var(--stage)}
.studio .workspace strong{overflow-wrap:anywhere}
.studio .mat{padding:30px 6px;display:grid;place-items:center}
.studio .board{position:relative;width:min(100%,324px,48vh);aspect-ratio:4/5;touch-action:none;user-select:none;box-shadow:0 0 0 5px #090b10,0 0 0 6px #444b57,0 16px 32px #0005}
.studio .board:focus-visible{outline:2px solid var(--mint);outline-offset:6px}
.studio .board svg{display:block;position:absolute;inset:0;z-index:1}
.studio .board [data-layer]{cursor:move;pointer-events:visiblePainted}
.studio .board .hoverBox{stroke:none}
.studio .board [data-layer]:hover .hoverBox{stroke:var(--mint);stroke-dasharray:4 3}
.studio .board .selectionBox{stroke:var(--mint);filter:drop-shadow(0 0 1px #000)}
.studio .board.gridOn:after{content:'';position:absolute;inset:0;pointer-events:none;background:linear-gradient(to right,#8797aa30 1px,transparent 1px),linear-gradient(to bottom,#8797aa30 1px,transparent 1px);background-size:6.25% 5%}
.studio .switches{justify-content:center;gap:16px}
.studio .switches label{margin:0}
.studio p{font-size:13px;color:var(--sub);margin:12px 0 0}
.studio .workspace p{text-align:center}
.studio p[role]{color:#ffcb8b;margin:0 0 14px}
.studio .tabs{gap:4px;background:var(--page);border-radius:12px;padding:4px;margin-bottom:18px}
.studio .tabs button{padding:8px 4px;flex:1;background:transparent;border-color:transparent;font-size:13px}
.studio .tabs button[aria-pressed=true]{background:var(--active)}
.studio .layerhead{margin-bottom:14px}
.studio .layerhead button,.studio .inline button{padding:7px}
.studio .dimensions{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.studio .dimensions label{display:grid;gap:5px;margin:0;font-size:12px;color:var(--sub)}
.studio .dimensions input,.studio .literal{width:100%;max-width:none}
.studio .inspector label,.studio .inspector summary{overflow-wrap:anywhere;min-width:0}
.studio .inspector select{flex:1}
.studio .inline label{flex:1}
.studio .action-row,.studio details{border-top:1px solid var(--line);padding:12px 0;margin-top:12px}
.studio summary{cursor:pointer;font-size:14px;color:var(--mint)}
@media(max-width:1050px){.studio .workbench{grid-template-columns:185px minmax(0,1fr) 280px;gap:10px}.studio section{padding:12px}.studio .kit button{padding:8px 2px}.studio .layerhead .bar{gap:4px}}
@media(max-width:860px){.studio .layers .before{box-shadow:inset 3px 0 var(--mint)}.studio .layers .after{box-shadow:inset -3px 0 var(--mint)}.studio .workbench{grid-template-columns:minmax(0,1fr) 285px}.studio .library{grid-column:1/-1}.studio .kit{grid-template-columns:repeat(7,1fr)}.studio .layers{display:flex;overflow:auto}.studio .layers button{flex:none;max-width:145px}.studio .library h3{margin:8px 0}}
@media(max-width:760px){.studio .workbench{display:flex;flex-direction:column}.studio .workspace{position:relative;top:0}.studio .kit{grid-template-columns:repeat(4,1fr)}.studio .tools small{margin-left:0}.studio .heading>.bar{gap:5px}.studio .heading button:not(.primary){padding:8px;font-size:13px}.studio .mat{padding:20px 4px}.studio .board{width:min(90%,32vh)}}
</style>
