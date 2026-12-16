import {defineConfig} from 'vite'
import vue from '@vitejs/plugin-vue'
import {gzipSync} from 'node:zlib'

export default defineConfig({
  plugins:[vue(),{
    name:'portable-preview',
    enforce:'post',
    generateBundle(_,assets){
      const html=assets['index.html']
      if(!html)return
      for(const [name,file] of Object.entries(assets)){
        if(file.type==='chunk' && file.isEntry){
          html.source=html.source.replace(/<script type="module"[^>]*><\/script>/,()=>'<script type="module">'+file.code.replaceAll('</script','<\\/script')+'</script>')
        }else if(name.endsWith('.css')){
          html.source=html.source.replace(/<link rel="stylesheet"[^>]*>/,()=>'<style>'+file.source+'</style>')
        }else continue
        delete assets[name]
      }
      this.emitFile({type:'asset',fileName:'index.html.gz',source:gzipSync(html.source,{level:9})})
    }
  }],
  build:{modulePreload:false}
})
