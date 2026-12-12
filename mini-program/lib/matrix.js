const width = 15;
const height = 16;
const pixels = width * height;
const clamp = value => Math.round(Math.max(0, Math.min(255, value)));
const empty = () => new Uint8Array(pixels);

function grayscale(rgba) {
  return Uint8Array.from({length: rgba.length / 4}, (_, i) => {
    const k = i * 4;
    return Math.round((rgba[k] * .2126 + rgba[k + 1] * .7152 + rgba[k + 2] * .0722) * rgba[k + 3] / 255);
  });
}

function rasterImage(canvas, image, settings) {
  const ratio = 4;
  canvas.width = width * ratio;
  canvas.height = height * ratio;
  const ctx = canvas.getContext('2d');
  const sideways = settings.angle % 180 !== 0;
  const xs = (sideways ? canvas.height : canvas.width) / image.width;
  const ys = (sideways ? canvas.width : canvas.height) / image.height;
  const zoom = settings.fit === 1 ? Math.max(xs, ys) : Math.min(xs, ys);
  const w = image.width * (settings.fit === 2 ? xs : zoom);
  const h = image.height * (settings.fit === 2 ? ys : zoom);
  ctx.save();
  ctx.translate(canvas.width / 2, canvas.height / 2);
  ctx.rotate(settings.angle * Math.PI / 180);
  ctx.drawImage(image, -w / 2, -h / 2, w, h);
  ctx.restore();
  const gray = grayscale(ctx.getImageData(0, 0, canvas.width, canvas.height).data);
  const frame = empty();
  for (let i = 0; i < pixels; i++) {
    const left = (i % width) * ratio;
    const top = Math.floor(i / width) * ratio;
    let sum = 0;
    for (let y = 0; y < ratio; y++) {
      for (let x = 0; x < ratio; x++) sum += gray[(top + y) * canvas.width + left + x];
    }
    frame[i] = Math.round(sum / (ratio * ratio));
  }
  return frame;
}

function adjust(frame, brightness, contrast, invert) {
  return frame.map(value => {
    const result = clamp((value * brightness / 100 - 128) * contrast / 100 + 128);
    return invert ? 255 - result : result;
  });
}

function rasterText(canvas, text, size, scroll) {
  if (!text) return [];
  const font = 'bold ' + size + 'px sans-serif';
  const measure = canvas.getContext('2d');
  measure.font = font;
  const metrics = measure.measureText(text);
  const strip = scroll ? Math.max(width, Math.ceil(metrics.width) + width + 3) : width;
  canvas.width = strip;
  canvas.height = height;
  const ctx = canvas.getContext('2d');
  ctx.font = font;
  ctx.textBaseline = 'alphabetic';
  ctx.fillStyle = '#fff';
  const ascent = metrics.actualBoundingBoxAscent;
  const descent = metrics.actualBoundingBoxDescent;
  const baseline = ascent > 0 && Number.isFinite(descent)
    ? Math.round((height + ascent - descent) / 2) : Math.round((height + size * .72) / 2);
  ctx.fillText(text, scroll ? width : Math.max(0, Math.floor((width - metrics.width) / 2)), baseline);
  const gray = grayscale(ctx.getImageData(0, 0, strip, height).data);
  return Array.from({length: scroll ? strip : 1}, (_, offset) =>
    Uint8Array.from({length: pixels}, (_, i) =>
      gray[Math.floor(i / width) * strip + (i % width + offset) % strip]));
}

function output(frame, mono, threshold) {
  return mono ? frame.map(value => value >= threshold ? 255 : 0) : frame;
}

function paint(canvas, frame) {
  const ctx = canvas.getContext('2d');
  const cell = canvas.width / width;
  ctx.fillStyle = '#ffffff';
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  frame.forEach((value, i) => {
    const strength = Math.sqrt(value / 255);
    ctx.fillStyle = value ? 'rgb(' + clamp(235 - strength * 36) + ',' +
      clamp(229 * (1 - strength)) + ',' + clamp(230 - strength * 190) + ')' : '#ebe7e7';
    ctx.beginPath();
    ctx.arc((i % width + .5) * cell, (Math.floor(i / width) + .5) * cell, cell * .29, 0, Math.PI * 2);
    ctx.fill();
  });
}

module.exports = {width, height, pixels, empty, rasterImage, adjust, rasterText, output, paint};
