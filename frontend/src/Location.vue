<script setup>
import {ref,onUnmounted} from 'vue'
defineProps(['modelValue','label'])
const emit=defineEmits(['update:modelValue'])
const query=ref(''),results=ref([]),status=ref(''),busy=ref(false)
let controller
onUnmounted(()=>controller?.abort())
async function search(){
  if(busy.value)return
  results.value=[]
  if(query.value.trim().length<2){status.value='Bitte mindestens zwei Zeichen eingeben.';return}
  busy.value=true
  controller=new AbortController()
  const timer=setTimeout(()=>controller.abort(),12000)
  try{
    const url=new URL('https://geocoding-api.open-meteo.com/v1/search')
    url.search=new URLSearchParams({language:'de',count:'6',name:query.value.trim()})
    const res=await fetch(url,{signal:controller.signal,referrerPolicy:'no-referrer'})
    if(!res.ok)throw Error()
    results.value=(await res.json()).results||[]
    status.value=results.value.length?'Ort auswählen':'Kein Treffer. Bitte anderen Namen versuchen.'
  }catch{status.value='Suche nicht erreichbar. Der bisherige Ort bleibt erhalten.'}
  finally{clearTimeout(timer);busy.value=false}
}
function select({name,latitude,longitude}){
  emit('update:modelValue',{name,latitude,longitude})
  results.value=[];query.value='';status.value=''
}
</script>
<template>
<div class="place">
  <strong>{{label}} · {{modelValue.name}}</strong>
  <small>{{modelValue.latitude.toFixed(3)}}, {{modelValue.longitude.toFixed(3)}}</small>
  <div class="flex gap-2"><input type="search" v-model="query" placeholder="Ort oder PLZ" aria-label="Ort oder PLZ" maxlength="80" @keydown.enter.prevent="search">
    <button type="button" aria-label="Ort suchen" :disabled="busy" @click="search"><Icon name="search"/></button></div>
  <small aria-live="polite">{{busy?'Suche läuft …':status}}</small>
  <button type="button" class="result" v-for="r in results" :key="r.id" @click="select(r)">{{[r.name,r.admin1,r.country].filter(Boolean).join(', ')}}</button>
  <small>Wetter und Suche · <a href="https://open-meteo.com/" target="_blank" rel="noreferrer">Open-Meteo</a> / GeoNames</small>
</div>
</template>
