<script setup>
import {ref,nextTick,onMounted} from 'vue'
import {editPin} from './pin.js'
const props=defineProps({disabled:Boolean})
const emit=defineEmits(['change','complete'])
const fields=[],digits=ref(Array(6).fill(''))
function focus(i){
  const field=fields[Math.max(0,Math.min(5,i))]
  field?.focus()
  field?.select()
}
function reset(){
  digits.value=Array(6).fill('')
  emit('change','')
  nextTick(()=>focus(0))
}
function put(i,text){
  if(props.disabled)return
  const result=editPin(digits.value,i,text)
  digits.value=result.digits
  fields[i].value=digits.value[i]
  emit('change',result.code)
  focus(result.focus)
  if(result.code)emit('complete',result.code)
}
function erase(e,i){
  if(e.key==="Delete"){e.preventDefault();put(i,'');return}
  if(e.key!=="Backspace")return
  e.preventDefault()
  const target=digits.value[i]?i:Math.max(0,i-1)
  put(target,'')
}
onMounted(()=>focus(0))
defineExpose({reset})
</script>
<template>
  <div class="pin-fields" role="group" aria-label="Geräte-PIN">
    <input v-for="(digit,i) in digits" :key="i" :ref="node=>fields[i]=node" :value="digit"
      :aria-label="'Ziffer '+(i+1)+' von 6'" :disabled="disabled" type="text" inputmode="numeric"
      :autocomplete="i===0?'one-time-code':'off'" :maxlength="i===0?6:1" pattern="[0-9]" required
      @input="put(i,$event.target.value)" @paste.prevent="put(i,$event.clipboardData.getData('text'))"
      @focus="$event.target.select()" @click="$event.target.select()"
      @keydown="erase($event,i)"
      @keydown.left.prevent="focus(i-1)" @keydown.right.prevent="focus(i+1)">
  </div>
</template>
<style scoped>
.pin-fields{display:grid;grid-template-columns:repeat(6,minmax(0,1fr));gap:clamp(4px,1.8vw,9px);margin:24px 0 20px}
.pin-fields input{width:100%;max-width:none;min-width:0;height:clamp(46px,14vw,62px);padding:0;margin:0;text-align:center;letter-spacing:0;font:600 clamp(21px,6vw,29px)/1 system-ui;font-variant-numeric:tabular-nums;border:1px solid #414754;background:#101217;border-radius:11px;caret-color:var(--mint)}
.pin-fields input:valid{color:var(--mint);background:var(--active);border-color:var(--rim)}
.pin-fields input:focus{outline:none;border-color:var(--mint);box-shadow:0 0 0 3px color-mix(in srgb,var(--mint) 15%,transparent)}
</style>
