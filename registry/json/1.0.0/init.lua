-- json 1.0.0 - converte valores em texto JSON e de volta.
--
-- No StoneScript:
--   var json = lua.Import("json")
--   var texto = json.encode([1, 2, 3])        // "[1,2,3]"
--   var dados = json.decode(texto)            // um array [1, 2, 3]
--   var cfg = json.decode(storage.Get("cfg")) // objetos: cfg.vidas, cfg.nome
-- No Lua:
--   local json = require("json")

local json = {}

-- Use json.null para gravar um null dentro de uma lista ou objeto.
json.null = setmetatable({}, { __tostring = function() return "null" end })

local escapes = {
  ['"'] = '\\"', ['\\'] = '\\\\', ['\b'] = '\\b', ['\f'] = '\\f',
  ['\n'] = '\\n', ['\r'] = '\\r', ['\t'] = '\\t',
}

local function encode_string(s)
  local out = s:gsub('[%c"\\]', function(c)
    return escapes[c] or string.format("\\u%04x", c:byte())
  end)
  return '"' .. out .. '"'
end

-- Uma tabela é lista se as chaves forem 1..n; a tabela vazia vira [].
local function is_list(t)
  local n = #t
  local count = 0
  for k in pairs(t) do
    if math.type(k) ~= "integer" or k < 1 or k > n then return false end
    count = count + 1
  end
  return count == n
end

local function encode(v, seen)
  local kind = type(v)
  if v == nil or v == json.null then
    return "null"
  elseif kind == "boolean" then
    return tostring(v)
  elseif kind == "number" then
    if v ~= v or v == math.huge or v == -math.huge then
      error("json: números infinitos ou NaN não existem em JSON", 0)
    end
    if math.type(v) == "integer" then return string.format("%d", v) end
    return string.format("%.14g", v)
  elseif kind == "string" then
    return encode_string(v)
  elseif kind == "table" then
    if seen[v] then error("json: a tabela contém ela mesma", 0) end
    seen[v] = true
    local parts = {}
    if is_list(v) then
      for i = 1, #v do parts[i] = encode(v[i], seen) end
      seen[v] = nil
      return "[" .. table.concat(parts, ",") .. "]"
    end
    local keys = {}
    for k in pairs(v) do
      if type(k) ~= "string" and type(k) ~= "number" then
        error("json: chave de tipo " .. type(k) .. " não pode virar JSON", 0)
      end
      keys[#keys + 1] = tostring(k)
    end
    table.sort(keys)
    for i, k in ipairs(keys) do
      local value = v[k]
      if value == nil then value = v[tonumber(k)] end
      parts[i] = encode_string(k) .. ":" .. encode(value, seen)
    end
    seen[v] = nil
    return "{" .. table.concat(parts, ",") .. "}"
  end
  -- Objetos do StoneScript (arrays chegam como tabelas): pelo texto.
  return encode_string(tostring(v))
end

function json.encode(v)
  return encode(v, {})
end

-- ------------------------------------------------------------ decode

local function fail(text, pos, what)
  local line = 1
  for _ in text:sub(1, pos - 1):gmatch("\n") do line = line + 1 end
  error(string.format("json: %s (linha %d, posição %d)", what, line, pos), 0)
end

local function skip(text, pos)
  return text:find("[^ \t\r\n]", pos) or #text + 1
end

local decode_value

local function decode_string(text, pos)
  local out = {}
  local i = pos + 1
  while true do
    local c = text:sub(i, i)
    if c == "" then fail(text, pos, "texto sem aspas de fechamento") end
    if c == '"' then return table.concat(out), i + 1 end
    if c == "\\" then
      local e = text:sub(i + 1, i + 1)
      local simple = { b = "\b", f = "\f", n = "\n", r = "\r", t = "\t", ['"'] = '"', ["\\"] = "\\", ["/"] = "/" }
      if simple[e] then
        out[#out + 1] = simple[e]
        i = i + 2
      elseif e == "u" then
        local hex = text:match("^%x%x%x%x", i + 2)
        if not hex then fail(text, i, "\\u precisa de 4 dígitos hexadecimais") end
        local code = tonumber(hex, 16)
        i = i + 6
        -- Pares substitutos (UTF-16) formam um caractere só.
        if code >= 0xD800 and code <= 0xDBFF then
          local low = text:match("^\\u(%x%x%x%x)", i)
          if low then
            code = 0x10000 + (code - 0xD800) * 0x400 + (tonumber(low, 16) - 0xDC00)
            i = i + 6
          end
        end
        out[#out + 1] = utf8.char(code)
      else
        fail(text, i, "escape desconhecido \\" .. e)
      end
    elseif c:byte() < 32 then
      fail(text, i, "caractere de controle dentro do texto")
    else
      local j = text:find('["\\%c]', i) or #text + 1
      out[#out + 1] = text:sub(i, j - 1)
      i = j
    end
  end
end

local function decode_list(text, pos)
  local list = {}
  pos = skip(text, pos + 1)
  if text:sub(pos, pos) == "]" then return list, pos + 1 end
  while true do
    local v
    v, pos = decode_value(text, pos)
    list[#list + 1] = v
    pos = skip(text, pos)
    local c = text:sub(pos, pos)
    if c == "]" then return list, pos + 1 end
    if c ~= "," then fail(text, pos, "esperava , ou ]") end
    pos = skip(text, pos + 1)
  end
end

local function decode_object(text, pos)
  local obj = {}
  pos = skip(text, pos + 1)
  if text:sub(pos, pos) == "}" then return obj, pos + 1 end
  while true do
    if text:sub(pos, pos) ~= '"' then fail(text, pos, "esperava o nome de um campo entre aspas") end
    local key
    key, pos = decode_string(text, pos)
    pos = skip(text, pos)
    if text:sub(pos, pos) ~= ":" then fail(text, pos, "esperava :") end
    local v
    v, pos = decode_value(text, skip(text, pos + 1))
    obj[key] = v
    pos = skip(text, pos)
    local c = text:sub(pos, pos)
    if c == "}" then return obj, pos + 1 end
    if c ~= "," then fail(text, pos, "esperava , ou }") end
    pos = skip(text, pos + 1)
  end
end

function decode_value(text, pos)
  pos = skip(text, pos)
  local c = text:sub(pos, pos)
  if c == "{" then return decode_object(text, pos) end
  if c == "[" then return decode_list(text, pos) end
  if c == '"' then return decode_string(text, pos) end
  for word, value in pairs({ ["true"] = true, ["false"] = false, ["null"] = json.null }) do
    if text:sub(pos, pos + #word - 1) == word then return value, pos + #word end
  end
  local num = text:match("^-?%d+%.?%d*[eE]?[-+]?%d*", pos)
  if num and num ~= "-" then
    local n = tonumber(num)
    if not n then fail(text, pos, "número inválido: " .. num) end
    return math.tointeger(n) or n, pos + #num
  end
  if c == "" then fail(text, pos, "o texto acabou antes da hora") end
  fail(text, pos, "valor inesperado '" .. c .. "'")
end

-- Devolve o valor do texto JSON. null vira json.null dentro de listas e
-- objetos (para não sumir da lista) e nil quando é o texto todo.
function json.decode(text)
  if type(text) ~= "string" then error("json.decode espera um texto", 2) end
  local v, pos = decode_value(text, 1)
  pos = skip(text, pos)
  if pos <= #text then fail(text, pos, "sobrou texto depois do valor") end
  if v == json.null then return nil end
  return v
end

return json
