<script setup>
import LayoutFace from './LayoutFace.vue'
import {computed,ref,onMounted,onUnmounted} from 'vue'
import {time} from './interval.js'
const props=defineProps(['config','timezone','state','colors'])
const now=ref(Date.now())
let timer
onMounted(()=>timer=setInterval(()=>now.value=Date.now(),500))
onUnmounted(()=>clearInterval(timer))
const pad=n=>String(n).padStart(2,'0')
const face=computed(()=>{
  const {config:c,state:s}=props
  let t=Math.max(0,Math.floor(((s?.elapsed||0)+(s?.started?now.value-s.started:0))/1000))
  const action=s?.started?'Pause':'Start'
  if(c.engine==='world-v1'){
    if(!Number.isInteger(c.offset))return ['Ortszeit','--:--','UTC']
    const n=Math.abs(c.offset)
    return ['Ortszeit',new Date(now.value+c.offset*60000).toISOString().slice(11,16),'UTC'+(c.offset<0?'−':'+')+pad(Math.floor(n/60))+':'+pad(n%60)]
  }
  if(c.engine==='countdown-v1'){
    const today=new Date(now.value).toLocaleDateString('sv-SE',{timeZone:props.timezone==='UTC0'?'UTC':'Europe/Berlin'})
    const days=(Date.parse(c.date)-Date.parse(today))/86400000
    return [days<0?'Seit':days?'Noch':'Heute',days?Math.abs(days)+(Math.abs(days)===1?' Tag':' Tage'):'!',c.date]
  }
  if(c.phases){
    t%=c.phases.reduce((sum,p)=>sum+p.seconds,0)
    for(const p of c.phases){
      if(t<p.seconds)return [p.label,time(p.seconds-t),action]
      t-=p.seconds
    }
    return ['Phase','–','']
  }
  const water=c.engine==='reminder-v1'
  if(water)t=Math.max(0,c.minutes*60-t)
  return [water?'Trinkpause':'Zeit',water&&!t?'Trinken!':pad(Math.floor(t/3600))+':'+time(t%3600),water?'Getrunken':action]
})
</script>
<template>
  <LayoutFace v-if="config.engine==='layout-v1'" :config="config" :colors="colors" :timezone="timezone" :now="now" :state="state"/>
  <template v-else>
  <small>{{config.title}}</small><em>{{face[0]}}</em>
  <b :class="{range:face[1].length>5}">{{face[1]}}</b><strong>{{face[2]}}</strong>
  </template>
</template>
