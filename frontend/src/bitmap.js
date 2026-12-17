import {font} from './gfxFont.js'

const encoder=new TextEncoder()
export const textBytes=value=>value instanceof Uint8Array?value:encoder.encode(String(value))

// Adafruit_GFX::drawChar reads columns from top to bottom, low bit first.
// Keep the original CP437 offset because the firmware uses the GFX default.
export function bitmap(value,x,y,size,align,paint){
  const chars=textBytes(value)
  const width=chars.length*6*size
  const left=x-(align==='center'?width/2:align==='right'?width:0)
  let path=''
  for(let i=0;i<chars.length;i++){
    const c=chars[i],offset=(c>=176?(c+1)&255:c)*5
    for(let col=0;col<5;col++){
      const bits=font.charCodeAt(offset+col)
      for(let row=0;row<8;row++){
        if(!(bits&(1<<row)))continue
        if(paint)paint(left+(i*6+col)*size,y+row*size,size,size)
        else path+='M'+(i*6+col)+' '+row+'h1v1h-1z'
      }
    }
  }
  return {path,left,y,size,width}
}

export function cityBytes(name){
  const replacements={ä:'ae',ö:'oe',ü:'ue',Ä:'Ae',Ö:'Oe',Ü:'Ue',ß:'ss'}
  const bytes=textBytes(name.replace(/[äöüÄÖÜß]/g,c=>replacements[c]))
  return bytes.length>20?new Uint8Array([...bytes.slice(0,17),46,46,46]):bytes
}
