local M = {}
local s = stone.audio.Load 'lib/b.wav'
local t = stone.audio:Load("sons/c.wav")
local load = stone.audio.Load
function M.play() s:Play() end
function M.length() return s.length + 0 * t.length end
return M
