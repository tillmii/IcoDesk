export function streamFrame(buffer, previous) {
  const packet = new Uint8Array(buffer)
  const format = packet[0]
  if (format > 2 || packet.length < 3 || (format === 2 && !previous))
    throw Error('Ungültiger Bildtyp')
  const raw = new Uint8Array(unpackFrame(buffer.slice(2)))
  if (format === 2) {
    for (let i=0; i<raw.length; i++) raw[i] ^= previous[i]
  }
  return {raw, direction:new DataView(buffer).getInt8(1)}
}

// Match Slide::distance and the 30 exported shell poses on one 250 ms timeline.
export function transition(elapsed, direction) {
  const t = Math.min(1, Math.max(0, elapsed / 250))
  const offset = 128 - Math.ceil(128 * (1-t) ** 2)
  const shell = 1 + (30 - direction * Math.floor(t * 30)) % 30
  return {offset, shell, done:t===1}
}

export function unpackFrame(buffer) {
  const size = 10273
  if (buffer.byteLength === size) return buffer
  const pairs = new Uint8Array(buffer)
  const raw = new Uint8Array(size)
  if (pairs.length % 2 || pairs.length > size) throw Error('Ungültige Bildlänge')
  let offset = 0
  for (let i=0; i<pairs.length; i+=2) {
    const end = offset + pairs[i]
    if (end === offset || end > size) throw Error('Ungültige Lauflänge')
    raw.fill(pairs[i+1],offset,end)
    offset = end
  }
  if (offset !== size) throw Error('Unvollständiges Bild')
  return raw.buffer
}

// The display reports positions in the saved, enabled list, including wraparound.
export function turnDirection(from, to, count, hint = 0) {
  if (from === to || count < 2 || from >= count || to >= count) return 0
  const forward = (to - from + count) % count
  if (forward * 2 === count) return hint || 1
  return forward * 2 < count ? 1 : -1
}

// ESP32 sends 16 little-endian RGB565 colors, low nibble first, then module index.
export function decodeFrame(buffer, rgba) {
  const bytes = new Uint8Array(buffer)
  if (bytes.length !== 32 + 128 * 80 + 1 || rgba.length !== 128 * 160 * 4)
    throw new Error('Ungültiges Displaybild')
  const palette = new Uint8ClampedArray(64)
  for (let i = 0; i < 16; i++) {
    const color = bytes[2*i] | bytes[2*i+1] << 8
    palette[4*i] = (color >> 11) * 255 / 31
    palette[4*i+1] = ((color >> 5) & 63) * 255 / 63
    palette[4*i+2] = (color & 31) * 255 / 31
    palette[4*i+3] = 255
  }
  const pixels = new Uint32Array(rgba.buffer, rgba.byteOffset, rgba.length / 4)
  const colors = new Uint32Array(palette.buffer)
  for (let i = 0; i < pixels.length; i += 2) {
    const pair = bytes[32 + i/2]
    pixels[i] = colors[pair & 15]
    pixels[i+1] = colors[pair >> 4]
  }
  return bytes.at(-1)
}
