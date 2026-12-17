<script setup>
defineProps({name:String,size:{default:20}})
const paths={
  Editor:'M4 20l5-1L21 7l-4-4L5 15zM14 6l4 4M4 21h16',
  text:'M4 7V4h16v3M12 4v16M8 20h8',
  number:'M10 3L6 21M18 3l-4 18M4 9h17M3 15h17',
  line:'M4 20L20 4',
  rect:'M3 5h18v14H3z',
  circle:'M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0',
  progress:'M2 8h20v8H2zM5 11v2M8 11v2M11 11v2M14 11v2',
  ring:'M12 3a9 9 0 1 1-9 9M12 7a5 5 0 1 1-5 5',
  copy:'M9 9h12v12H9zM15 5V3H3v12h2',
  redo:'M20 11a8 8 0 1 0-1 6M20 4v7h-7',
  trash:'M3 6h18M9 6V3h6v3M5 6l1 13a2 2 0 0 0 2 2h8a2 2 0 0 0 2-2l1-13M10 10v7m4-7v7',
  Marketplace:'M3 10v11h18V10M2 9l2-6h16l2 6a2.5 2.5 0 0 1-5 0 2.5 2.5 0 0 1-5 0 2.5 2.5 0 0 1-5 0 2.5 2.5 0 0 1-5 0M9 21v-6h6v6',
  System:'M2 12h5l3-9 4 18 3-9h5',
  download:'M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5',
  brand:'M12 1 22 8 18 20 6 20 2 8Z M2 8H22L12 20 2 8 M6 20 12 1 18 20',
  Gerät:'M5 3h14q2 0 2 2v12q0 2-2 2H5q-2 0-2-2V5q0-2 2-2 M8 22h8 M10 15h4',
  Module:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
  Design:'M12 21a9 9 0 1 1 9-9q0 4-4 4h-3q-2 0-1 2t-1 3 M7 11h.2M10 7h.2M15 7.5h.2M17 11h.2',
  Weather:'M7 11a5 5 0 1 1 9-3M8 1v1M2 4l1 1M1 10h2M14 3l1-1M8 20a4 4 0 1 1 1-8 6 6 0 0 1 11 2 3 3 0 0 1-1 6Z',
  DateTime:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M12 6v6l4 2',
  Logo:'M12 2 21 7v10l-9 5-9-5V7Z M3 7l9 5 9-5M12 12v10',
  WiFi:'M2 8a16 16 0 0 1 20 0M5 12a11 11 0 0 1 14 0M8.5 16a5.5 5.5 0 0 1 7 0M12 20h.1',
  left:'M15 6l-6 6 6 6',right:'M9 6l6 6-6 6',down:'M6 9l6 6 6-6',up:'M6 15l6-6 6 6',
  save:'M5 3h11l5 5v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2ZM7 3v6h8V3M7 21v-8h10v8',
  check:'M4 12l5 5L20 6',reset:'M4 11a8 8 0 1 1 1 6M4 4v7h7',
  expand:'M4 9V4h5M15 4h5v5M4 15v5h5M20 15v5h-5',close:'M5 5l14 14M19 5 5 19',
  lock:'M7 10V7a5 5 0 1 1 10 0v3M5 10h14v11H5z M12 15v2',
  search:'M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0M15 15l6 6',
  eye:'M2 12Q12 -3 22 12Q12 27 2 12M15 12a3 3 0 1 1-6 0 3 3 0 0 1 6 0',
  drag:'M9 5h.1M15 5h.1M9 12h.1M15 12h.1M9 19h.1M15 19h.1',
  pin:'M12 22S4 14 4 9a8 8 0 0 1 16 0c0 5-8 13-8 13ZM15 9a3 3 0 1 1-6 0 3 3 0 0 1 6 0'
}
</script>
<template><svg :width="size" :height="size" viewBox="0 0 24 24" fill="none" stroke="currentColor" :stroke-width="name==='drag'?3:1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path :d="paths[name]||paths.Module"/></svg></template>
