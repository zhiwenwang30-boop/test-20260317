const inputs = {
  bin: document.getElementById('binInput'),
  dec: document.getElementById('decInput'),
  hex: document.getElementById('hexInput')
};

const statusEl = document.getElementById('status');
let isUpdating = false;

function setStatus(message, isError = false) {
  statusEl.textContent = message;
  statusEl.classList.toggle('error', isError);
}

function validate(value, base) {
  const text = value.trim();
  if (!text) return { ok: true, empty: true };

  const patterns = {
    2: /^[01]+$/,
    10: /^-?\d+$/,
    16: /^[0-9a-fA-F]+$/
  };

  return patterns[base].test(text)
    ? { ok: true, empty: false }
    : { ok: false, empty: false };
}

function convertFrom(value, base) {
  const decimal = parseInt(value.trim(), base);
  return {
    bin: decimal.toString(2),
    dec: decimal.toString(10),
    hex: decimal.toString(16).toUpperCase()
  };
}

function clearOthers(activeKey) {
  for (const key of Object.keys(inputs)) {
    if (key !== activeKey) {
      inputs[key].value = '';
    }
  }
}

function handleInput(activeKey, base) {
  if (isUpdating) return;

  const currentValue = inputs[activeKey].value;
  const result = validate(currentValue, base);

  if (result.empty) {
    isUpdating = true;
    clearOthers(activeKey);
    isUpdating = false;
    setStatus('已清空，等待输入');
    return;
  }

  if (!result.ok) {
    setStatus('输入格式不正确，请检查当前进制的字符范围。', true);
    return;
  }

  const converted = convertFrom(currentValue, base);

  isUpdating = true;
  inputs.bin.value = converted.bin;
  inputs.dec.value = converted.dec;
  inputs.hex.value = converted.hex;
  isUpdating = false;

  setStatus('转换成功');
}

inputs.bin.addEventListener('input', () => handleInput('bin', 2));
inputs.dec.addEventListener('input', () => handleInput('dec', 10));
inputs.hex.addEventListener('input', () => handleInput('hex', 16));
