<script setup>
import {computed} from 'vue'
import {bitmap} from './bitmap.js'
const props=defineProps({value:{required:true},y:Number,x:{default:64},size:{default:1},align:{default:'center'},ink:String,editable:Boolean})
const run=computed(()=>bitmap(props.value,props.x,props.y,props.size,props.align))
</script>
<template>
  <g stroke="none" :fill="ink" shape-rendering="crispEdges">
    <rect v-if="editable" :x="run.left" :y="y" :width="run.width" :height="8*size" fill="transparent"/>
    <path :transform="'translate('+run.left+' '+y+') scale('+size+')'" :d="run.path"/>
  </g>
</template>
