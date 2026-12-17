import {bitmap} from './bitmap.js'
import {elementBox} from './editor.js'
import {element,resolve} from './layout.js'

const f=Math.fround
const round=n=>Math.sign(n)*Math.round(Math.abs(n))

export function prepare(config,state,data,palette){
  const get=v=>resolve(v,config,state,data)
  return config.definition.layout.map(e=>{
    // Partially typed dimensions must never drive an unbounded drawing loop.
    if(!element(e))return {show:false}
    const value=get(e.value),max=f(parseFloat(get(e.max))),color=get(e.color)
    const n=f(parseFloat(value)||0)
    const ratio=max>0?f(n/max):0
    return {...e,stroke:e.stroke||(e.type==='ring'?5:1),
      ratio:Number.isFinite(ratio)?Math.min(1,Math.max(0,ratio)):0,
      show:!['false','0','--'].includes(String(get(e.visible))),
      ink:/^#[0-9a-f]{6}$/i.test(color)?color:Object.hasOwn(palette,color)?palette[color]:palette.foreground,
      content:e.type==='number'&&value!=='--'?n.toFixed(e.decimals||0):value}
  })
}
export function rgb565(hex){
  const n=parseInt(hex.slice(1),16)
  return ((n&0xf80000)>>8)|((n&0xfc00)>>5)|((n&0xf8)>>3)
}

// Same packed representation as /api/display. Keep the final module byte zero.
export function raster(elements,background){
  const frame=new Uint8Array(32+128*80+1)
  const palette=[]
  function index(hex){
    const c=rgb565(hex)
    const i=palette.indexOf(c)
    if(i>=0)return i
    if(palette.length===16)return 0
    const slot=palette.push(c)-1
    frame[slot*2]=c
    frame[slot*2+1]=c>>8
    return slot
  }
  let ink=index(background)
  function pixel(x,y){
    if(x<0||x>=128||y<0||y>=160)return
    const k=32+y*64+(x>>1)
    frame[k]=x&1?(frame[k]&15)|(ink<<4):(frame[k]&240)|ink
  }
  function fill(x,y,w,h){
    const right=Math.min(128,x+w),bottom=Math.min(160,y+h)
    for(let j=Math.max(y,0);j<bottom;j++)
      for(let i=Math.max(x,0);i<right;i++)pixel(i,j)
  }
  // Midpoint circle. Spans between mirrored boundary pixels form the GFX brush.
  function circle(x,y,r,solid){
    function pair(a,b){
      if(solid)fill(x+a,y-b,1,2*b+1)
      else {pixel(x+a,y-b);pixel(x+a,y+b)}
    }
    let a=0,b=r,error=1-r
    while(a<=b){
      pair(a,b);pair(-a,b);pair(b,a);pair(-b,a)
      if(error>=0)error-=2*--b
      error+=2*++a+1
    }
  }
  function line(x,y,u,v,s){
    if(s>1){
      const dx=u-x,dy=v-y,n=Math.max(1,Math.abs(dx),Math.abs(dy))
      for(let i=0;i<=n;i++)circle(x+Math.trunc(i*dx/n),y+Math.trunc(i*dy/n),s>>1,true)
      return
    }
    const steep=Math.abs(v-y)>Math.abs(u-x)
    if(steep){[x,y]=[y,x];[u,v]=[v,u]}
    if(x>u)[x,y,u,v]=[u,v,x,y]
    const dx=u-x,dy=Math.abs(v-y),step=y<v?1:-1
    let error=dx>>1
    for(;x<=u;x++){
      if(steep)pixel(y,x)
      else pixel(x,y)
      error-=dy
      if(error<0){y+=step;error+=dx}
    }
  }
  for(const e of elements){
    if(!e.show)continue
    const {type,x,y,radius:r,stroke:s}=e
    ink=index(e.ink)
    if(type==='text'||type==='number'){
      bitmap(e.content,x,y,e.size||1,e.align,fill)
    }else if(type==='line')line(x,y,e.x2,e.y2,s)
    else if(type==='rect'||type==='progress'){
      const {x:a,y:b,width:w,height:h}=elementBox(e)
      const iw=w-2*s,ih=h-2*s
      if((type==='rect'&&e.fill)||iw<=0||ih<=0){fill(a,b,w,h);continue}
      fill(a,b,w,s);fill(a,b+h-s,w,s)
      fill(a,b+s,s,ih);fill(a+w-s,b+s,s,ih)
      if(type==='progress'){
        const height=e.vertical?Math.trunc(f(ih*e.ratio)):ih
        fill(a+s,b+h-s-height,e.vertical?iw:Math.trunc(f(iw*e.ratio)),height)
      }
    }else if(type==='circle'){
      if(e.fill||s===1)circle(x,y,r,e.fill)
      else {
        const outer=r+s/2,inner=Math.max(0,r-s/2)
        for(let j=-Math.floor(outer);j<=outer;j++){
          const edge=Math.floor(Math.sqrt(outer*outer-j*j))
          const gap=Math.ceil(Math.sqrt(Math.max(0,inner*inner-j*j)))
          fill(x-edge,y+j,edge-gap+1,1)
          fill(x+gap,y+j,edge-gap+1,1)
        }
      }
    }else if(type==='ring'){
      if(s>1)circle(x,y,r,false)
      const degrees=Math.trunc(f(360*e.ratio))
      for(let i=0;i<degrees;i++){
        const a=f(i*f(0.017453293))
        circle(x+round(f(f(Math.sin(a))*r)),y-round(f(f(Math.cos(a))*r)),s>>1,true)
      }
    }
  }
  return frame
}
