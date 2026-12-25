local M = {}
local s = stone.audio.Load 'lib/b.wav'
function M.play() s:Play() end
function M.length() return s.length end
return M
