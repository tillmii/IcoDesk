<script setup>
import {ref,computed,watch} from 'vue'
import {canPersist,setPersistent} from './layout.js'
const props=defineProps(['doc'])
const name=ref(''),kind=ref('number'),event=ref('onClick')
const kinds={number:'Zahl',text:'Text',checkbox:'Schalter',color:'Farbe',select:'Auswahl',date:'Datum',time:'Uhrzeit',state:'Zähler'}
const names=computed(()=>Object.keys(props.doc.state||{}))
watch(()=>props.doc.actions,()=>{
  for(const k of props.doc.persist||[])if(!canPersist(props.doc,k))setPersistent(props.doc,k,false)
},{deep:true})
const free=computed(()=>/^[A-Za-z][A-Za-z0-9_]{0,19}$/.test(name.value)&&!['constructor','prototype'].includes(name.value)&&
  (kind.value==='state'?names.value.length<16&&!names.value.includes(name.value):
    (props.doc.settings||[]).length<12&&!props.doc.settings?.some(f=>f.key===name.value)))
function add(){
  if(!free.value)return
  const d=props.doc,key=name.value,type=kind.value
  if(type==='state'){
    d.state??={}
    d.state[key]=0
  }else{
    d.settings??=[]
    const defaults={number:1,text:'Text',checkbox:true,color:'#63edc1',select:'A',date:'2027-01-01',time:'12:00'}
    const field={key,type,label:key,default:defaults[type]}
    if(type==='number')Object.assign(field,{min:0,max:100})
    if(type==='select')field.options=['A','B']
    d.settings.push(field)
  }
  name.value=''
}
function action(){
  const d=props.doc
  d.actions??={}
  d.actions[event.value]??=[]
  d.actions[event.value].push({type:'increment',target:names.value[0],value:1})
}
function options(f,v){
  f.options=v.split(',').map(s=>s.trim())
  if(!f.options.includes(f.default))f.default=f.options[0]
}
</script>
<template>
<p>Optionen erscheinen später in der Modulverwaltung. Nur installierte Module speichern Zähler auf dem Gerät.</p>
<label>Typ<select v-model="kind"><option v-for="(label,k) in kinds" :value="k" :key="k">{{label}}</option></select></label>
<label>Schlüssel<input v-model="name" maxlength="20" placeholder="z. B. punkte"></label>
<p v-if="name&&!free">Freien Namen mit Buchstaben, Ziffern und _ wählen oder Platz schaffen.</p>
<button :disabled="!free" @click="add">+ {{kind==='state'?'Zähler':'Option'}}</button>
<details v-for="(f,i) in doc.settings" :key="f.key">
  <summary>{{f.key}} · {{kinds[f.type]}}</summary>
  <label>Beschriftung<input v-model="f.label" maxlength="48"></label>
  <template v-if="f.type==='number'">
    <label>Minimum<input type="number" v-model.number="f.min"></label>
    <label>Maximum<input type="number" v-model.number="f.max"></label>
  </template>
  <label v-if="f.type==='select'">Liste (Komma)<input :value="f.options.join(', ')" @change="options(f,$event.target.value)"></label>
  <label>Standard
    <select v-if="f.type==='select'" v-model="f.default"><option v-for="v in f.options" :key="v">{{v}}</option></select>
    <input v-else-if="f.type==='number'" type="number" v-model.number="f.default">
    <input v-else-if="f.type==='checkbox'" type="checkbox" v-model="f.default">
    <input v-else :type="f.type" v-model="f.default" maxlength="40">
  </label>
  <button @click="doc.settings.splice(i,1)">Option entfernen</button>
</details>
<div v-for="k in names" :key="k">
  <div class="inline">
  <label>{{k}}<input type="number" v-model.number="doc.state[k]" aria-label="Startwert"></label>
  <button :disabled="Object.values(doc.actions||{}).some(list=>list.some(a=>a.target===k))" :aria-label="k+' entfernen'" @click="setPersistent(doc,k,false);delete doc.state[k]"><Icon name="trash" size="15"/></button>
  </div>
  <label v-if="canPersist(doc,k)">Nach Neustart behalten
    <input type="checkbox" :aria-label="k+' nach Neustart behalten'" :checked="doc.persist?.includes(k)" @change="setPersistent(doc,k,$event.target.checked)">
  </label>
  <small v-else>{{doc.actions?.onClick?.some(a=>a.daily)&&['done','best','streak'].includes(k)?'Automatisch als Tagesziel gespeichert':'Puls bleibt temporär'}}</small>
</div>
<template v-if="names.length">
  <h3>Aktionen</h3>
  <label>Ereignis<select v-model="event"><option value="onClick">Beim Tippen</option><option value="onNewDay">Neuer Tag</option></select></label>
  <div v-for="(a,i) in doc.actions?.[event]" :key="i" class="action-row">
    <label>Zähler<select v-model="a.target"><option v-for="k in names" :key="k">{{k}}</option></select></label>
    <label>Aktion<select v-model="a.type" @change="a.value??=1;delete a.daily;delete a.pulseMs">
      <option value="increment">Erhöhen</option><option value="decrement">Verringern</option><option value="set">Setzen</option>
      <option value="toggle">Umschalten</option><option value="reset">Zurücksetzen</option>
    </select></label>
    <label v-if="!['toggle','reset'].includes(a.type)">Wert<input v-model="a.value" list="action-sources"></label>
    <label v-if="a.type==='set'">Puls in ms
      <input type="number" min="100" max="60000" placeholder="Dauerhaft" :value="a.pulseMs" @input="$event.target.value?a.pulseMs=Number($event.target.value):delete a.pulseMs">
    </label>
    <p v-if="a.daily">Tagesziel mit Serie und Rekord</p>
    <button @click="doc.actions[event].splice(i,1)">Aktion entfernen</button>
  </div>
  <datalist id="action-sources"><option v-for="f in doc.settings?.filter(f=>f.type==='number')" :key="f.key" :value="'{{settings.'+f.key+'}}'">{{f.label}}</option></datalist>
  <button :disabled="doc.actions?.[event]?.length>=16" @click="action">+ Aktion</button>
</template>
</template>
