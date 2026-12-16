import {ref, watch, onUnmounted} from 'vue'
import {decodeFrame, streamFrame, transition} from './display.js'

const key = 'icodesk-live-session'
const idleMs = 200
const motionMs = 84
export function useDisplay(notify, design = () => '') {
  const live = ref(false), canvas = ref(), index = ref(0), status = ref('')
  const fps = ref(0)
  let since = 0, changed = 0
  let fastUntil = 0
  function resetRate() {
    since = performance.now()
    changed = fps.value = 0
  }
  let session, timer, request, socket, watchdog, animation, renew
  const streaming = ref(false)
  const shell = ref(1), motion = ref('')
  function cancelSlide() {
    if (animation) cancelAnimationFrame(animation)
    animation = null
    shell.value = 1
  }
  function closeSocket() {
    cancelSlide()
    renew = null
    clearTimeout(watchdog)
    const old = socket
    socket = null
    streaming.value = false
    old?.close()
  }
  function pause() {
    closeSocket()
    resetRate()
    clearTimeout(timer)
    request?.abort()
    request = null
  }
  function stop() {
    pause()
    session = null
    live.value = false
  }
  function lock() {
    stop()
    try { sessionStorage.removeItem(key) } catch {}
  }
  function authHeaders() { return session?.headers || {} }
  async function frame(current, signal) {
    const colors = design()
    const headers = {...current.headers}
    if (colors || current.preview) headers['X-IcoDesk-Colors'] = colors || 'reset'
    if (colors) current.preview = true
    const response = await fetch('/api/display?since=' + current.id, {
      headers, signal, cache: 'no-store'
    })
    if (response.ok && !colors) current.preview = false
    if (response.status === 204 && current.id) return false
    if (response.status !== 200) throw new Error(String(response.status))
    const bytes = await response.arrayBuffer()
    if (signal.aborted) return
    current.index = decodeFrame(bytes, current.image.data)
    current.id = response.headers.get('X-Frame-Id') || ''
    const token = response.headers.get('X-IcoDesk-Session')
    if (token) {
      current.headers = {'X-IcoDesk-Session':token}
      try { sessionStorage.setItem(key,token) } catch {}
    }
    return true
  }
  function paint() {
    if (!canvas.value || !session) return
    canvas.value.getContext('2d').putImageData(session.image, 0, 0)
    index.value = session.index
  }
  function slide(direction) {
    cancelSlide()
    const ctx = canvas.value.getContext('2d')
    const outgoing = ctx.getImageData(0,0,128,160)
    index.value = session.index
    let start, previous, count = 0, gap = 0
    function draw(time) {
      if (start === undefined) start = previous = time
      const {offset,shell:pose,done} = transition(time-start,direction)
      shell.value = pose
      ctx.putImageData(outgoing,-direction*offset,0)
      ctx.putImageData(session.image,direction*(128-offset),0)
      gap = Math.max(gap,time-previous)
      previous = time
      if (!done) {
        count++
        animation = requestAnimationFrame(draw)
      } else {
        animation = null
        motion.value = `${Math.round(count*1000/(time-start))} FPS · ${count+1} Bilder in ${Math.round(time-start)} ms · längster Abstand ${Math.round(gap)} ms`
      }
    }
    animation = requestAnimationFrame(draw)
  }
  function received(fresh, direction=0) {
    if (fresh) {
      if (direction && session.index !== index.value && canvas.value &&
          typeof requestAnimationFrame === 'function' && !matchMedia('(prefers-reduced-motion: reduce)').matches)
        slide(direction)
      else if (!animation || session.index !== index.value) {
        cancelSlide()
        paint()
      }
      changed++
      fastUntil = performance.now() + 500
    }
    const elapsed = performance.now() - since
    if (elapsed >= 2000) {
      fps.value = Math.round(changed * 10000 / elapsed) / 10
      since += elapsed
      changed = 0
    }
    status.value = ''
  }
  watch(design,()=>renew?.())
  function connect() {
    if (!session || document.hidden) return
    const token = session.headers['X-IcoDesk-Session']
    if (!token || typeof location === 'undefined' || typeof WebSocket === 'undefined')
      return poll()
    const current = session
    let previous
    function fallback() {
      if (current !== session) return
      closeSocket()
      clearTimeout(timer)
      current.retryAt = performance.now()+15000
      current.id = ''
      poll()
    }
    try { socket = new WebSocket('ws://'+location.hostname+':81/api/stream') }
    catch { return fallback() }
    const ws = socket
    ws.binaryType = 'arraybuffer'
    function heartbeat() {
      if (ws !== socket) return
      if (ws.readyState !== WebSocket.OPEN) return fallback()
      const colors = design()
      ws.send(token + (colors || (current.preview ? 'reset' : '')))
      current.preview = !!colors
      clearTimeout(timer)
      timer = setTimeout(heartbeat,1000)
    }
    watchdog = setTimeout(fallback,3000)
    ws.onopen = () => {
      if (socket !== ws) return
      renew = heartbeat
      heartbeat()
    }
    ws.onclose = () => { if (ws === socket) fallback() }
    ws.onmessage = ({data}) => {
      if (ws !== socket) return
      clearTimeout(watchdog)
      watchdog = setTimeout(fallback,3500)
      const fresh = data.byteLength !== 1
      let direction = 0
      if (fresh) {
        try {
          const decoded = streamFrame(data,previous)
          previous = decoded.raw
          direction = decoded.direction
          current.index = decodeFrame(previous.buffer,current.image.data)
          ws.send('+')
        }
        catch { return fallback() }
      }
      streaming.value = true
      received(fresh,direction)
    }
  }
  async function start(pin) {
    let token
    if (!pin) {
      try { token = sessionStorage.getItem(key) } catch {}
      if (!token) return false
    }
    const headers = token ? {'X-IcoDesk-Session':token} : {'X-IcoDesk-Pin':pin}
    const current = {headers, id:'', image:new ImageData(128,160)}
    try { await frame(current, AbortSignal.timeout(5000)) }
    catch(e) {
      if (e.message === '403') lock()
      throw e
    }
    session = current
    resetRate()
    index.value = current.index
    status.value = ''
    live.value = true
    if (!document.hidden) timer = setTimeout(connect, 0)
    return true
  }
  async function poll() {
    if (!session || document.hidden) return
    const controller = request = new AbortController()
    const timeout = setTimeout(() => controller.abort(), 4000)
    const started = performance.now()
    try {
      const fresh = await frame(session, controller.signal)
      if (request !== controller) return
      if (controller.signal.aborted) throw new Error()
      received(fresh)
    } catch (e) {
      if (request !== controller) return
      if (e.message === '403') {
        lock()
        notify('Bitte Livebild erneut freischalten.')
        return
      }
      status.value = 'Bild pausiert · Verbinde erneut …'
    } finally {
      clearTimeout(timeout)
    }
    const now = performance.now()
    const interval = now < fastUntil ? motionMs : idleMs
    request = null
    if (!status.value && session.retryAt && now >= session.retryAt) return connect()
    timer = setTimeout(poll, status.value ? 2000 : Math.max(0, interval - (now-started)))
  }
  async function send(action) {
    if (!session || status.value) return
    const current = session
    try {
      const res = await fetch('/api/display', {method:'POST', headers:session.headers,
        body:action, signal:AbortSignal.timeout(3000)})
      if (!res.ok) throw new Error()
      if (session === current && !document.hidden) {
        fastUntil = performance.now() + 500
        if (!request && !socket) {
          clearTimeout(timer)
          timer = setTimeout(poll, 0)
        }
      }
    } catch { notify('Eingabe nicht bestätigt.') }
  }
  function visibility() {
    pause()
    if (!document.hidden && session) connect()
  }
  document.addEventListener('visibilitychange', visibility)
  onUnmounted(() => {
    stop()
    document.removeEventListener('visibilitychange', visibility)
  })
  return {live, canvas, index, status, fps, streaming, shell, motion, start, stop, lock, authHeaders, send, paint}
}
