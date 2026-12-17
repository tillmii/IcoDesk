<script setup>
import BitmapText from './BitmapText.vue'
import LayoutFace from './LayoutFace.vue'
import {computed,ref,onMounted,onUnmounted} from 'vue'
import {time} from './interval.js'
const props=defineProps(['config','timezone','state','colors'])
const now=ref(Date.now())
let timer
onMounted(()=>timer=setInterval(()=>now.value=Date.now(),500))
onUnmounted(()=>clearInterval(timer))
const pad=n=>String(n).padStart(2,'0')
const palette=computed(()=>props.colors||{background:'#0b0e13',foreground:'#ffffff',accent:'#63edc1',danger:'#ff8499'})
const face=computed(()=>{
  const line=(value,y,size=1,ink=palette.value.foreground)=>({value,y,size,ink})
  const accent=palette.value.accent
  const {config:c,state:s}=props
  let t=Math.max(0,Math.floor(((s?.elapsed||0)+(s?.started?now.value-s.started:0))/1000))
  const action=s?.started?'Klick: Pause':'Klick: Start'
  if(c.engine==='world-v1'){
    if(!Number.isInteger(c.offset))return {lines:[line('--:--',62,3)]}
    const n=Math.abs(c.offset)
    return {lines:[line(new Date(now.value+c.offset*60000).toISOString().slice(11,16),62,3),
      line('UTC'+(c.offset<0?'-':'+')+pad(Math.floor(n/60))+':'+pad(n%60),119,1,accent)]}
  }
  if(c.engine==='countdown-v1'){
    const today=new Date(now.value).toLocaleDateString('sv-SE',{timeZone:props.timezone==='UTC0'?'UTC':'Europe/Berlin'})
    const days=(Date.parse(c.date)-Date.parse(today))/86400000
    const lines=[line(days<0?'Seit':days?'Noch':'Heute',40,2)]
    if(days)lines.push(line(Math.abs(days),73,3),line(Math.abs(days)===1?'Tag':'Tage',106))
    return {lines:[...lines,line(c.date,134,1,accent)]}
  }
  if(c.phases){
    t%=c.phases.reduce((sum,p)=>sum+p.seconds,0)
    for(const p of c.phases){
      if(t<p.seconds)return {lines:[line(p.label,41,2),line(time(p.seconds-t),73,3),line(action,136)],progress:Math.floor(106*t/p.seconds)}
      t-=p.seconds
    }
    return {lines:[]}
  }
  const water=c.engine==='reminder-v1'
  if(water)t=Math.max(0,c.minutes*60-t)
  const clock=pad(Math.floor(t/3600))+':'+time(t%3600)
  return {lines:[water&&!t?line('Trinken!',67,2,palette.value.danger):line(clock,67,t<360000?2:1),
    line(water?'Klick: Getrunken':action,136)]}
})
</script>
<template>
  <LayoutFace v-if="config.engine==='layout-v1'" :config="config" :colors="colors" :timezone="timezone" :now="now" :state="state"/>
  <svg v-else viewBox="0 0 128 160" width="100%" height="100%" :style="{background:palette.background}" aria-hidden="true">
    <BitmapText :value="config.title" :y="14" :ink="palette.accent"/>
    <BitmapText v-for="row in face.lines" :key="row.y" v-bind="row"/>
    <g v-if="face.progress!==undefined" shape-rendering="crispEdges">
      <rect x="10.5" y="112.5" width="107" height="5" fill="none" :stroke="palette.accent"/>
      <rect x="11" y="113" :width="face.progress" height="4" :fill="palette.accent"/>
    </g>
  </svg>
</template>
