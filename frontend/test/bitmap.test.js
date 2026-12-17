import test from 'node:test'
import assert from 'node:assert/strict'
import {existsSync,readFileSync} from 'node:fs'
import {font} from '../src/gfxFont.js'
import {bitmap,cityBytes} from '../src/bitmap.js'

const source=new URL('../../.pio/libdeps/esp32doit-devkit-v1/Adafruit GFX Library/glcdfont.c',import.meta.url)
test('all glyph columns match the local ESP32 dependency',{skip:!existsSync(source)},()=>{
  const table=readFileSync(source,'utf8').split('PROGMEM = {')[1].split('};')[0].replace(/\/\/.*$/gm,'')
  assert.deepEqual([...font].map(c=>c.charCodeAt(0)),table.match(/0x[0-9a-f]+/gi).map(Number))
})
test('GFX cells use six columns including spacing, with upper-left origins',()=>{
  assert.equal(font.length,1280)
  assert.equal(bitmap('12:45',64,63,4,'center').left,4)
  assert.equal(bitmap('12:45',128,63,4,'right').left,8)
  const {path,width,left}=bitmap('! !',0,2,1,'left')
  assert.equal(width,18)
  assert.equal(left,0)
  assert(path.includes('M2 0h1v1h-1z')&&path.includes('M14 6h1v1h-1z'))
  assert(!path.includes('M2 5h1v1h-1z'))
})
test('weather labels use the same replacements and byte limit as the device',()=>{
  assert.equal(Buffer.from(cityBytes('München')).toString(),'Muenchen')
  assert.equal(Buffer.from(cityBytes('123456789012345678901')).toString(),'12345678901234567...')
})
