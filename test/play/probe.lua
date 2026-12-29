-- Plays the game by a plan, and logs its variables by name from the link map.
-- pinesy-harness runs it (PINESY_HARNESS_PROBE). RICK_PLAN names the plan, a
-- file with one step a line; RICK_MAP the link map; RICK_LOG the log.
--   T down KEY    T up KEY     the keys of the machine's matrix: 0-9 A-Z ENTER SPACE
--   T poke NAME OFFSET HEX     bytes to a variable in main memory
--   T show NAME LEN            one line in the log
--   T cpu                   PC, SP and the MMU slots
--   T page PAGE OFFSET LEN  bytes of an 8K page
--   T regs                  the NextRegs of the picture
--   T layer2 NAME           Layer 2 and its palette, as pinesy-harness saves them
--   T nextreg REG VALUE     writes a NextReg, as 0x05 for 60 Hz
--   T ay FILE               from now on, the registers of the AY when they change
--   T snap NAME                a snapshot
--   T trace FILE            from now on, the state after every pass, for replay.py
--   T watch NAME LEN           from now on, a line each time that it changes
-- T is in seconds of the machine from power on.
local pinesy = ...
local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local ram = emu.item(machine.devices[":ram"].items["0/m_pointer"])
local log = assert(io.open(os.getenv("RICK_LOG"), "w"))
local pages = {[2] = 10, [3] = 11, [4] = 4, [5] = 5, [6] = 0, [7] = 1}

local where = {}
for line in io.lines(os.getenv("RICK_MAP")) do
  local name, value = line:match("^_(%S+)%s*=%s*%$(%x+) ; addr, public")
  if name then where[name] = tonumber(value, 16) & 0xffff end
end

local function place(name)
  local a = where[name] or error("no variable " .. name)
  return 0x40000 + pages[a >> 13] * 0x2000 + (a & 0x1fff)
end

local function read(name, n)
  local s = pinesy.ram_read(place(name), n)
  return (s:gsub(".", function(c) return string.format("%02x", c:byte()) end))
end

local rows = {
  {"CAPS", "Z", "X", "C", "V"}, {"A", "S", "D", "F", "G"}, {"Q", "W", "E", "R", "T"}, {"1", "2", "3", "4", "5"},
  {"0", "9", "8", "7", "6"}, {"P", "O", "I", "U", "Y"}, {"ENTER", "L", "K", "J", "H"}, {"SPACE", "SYM", "M", "N", "B"},
}
local matrix = {}
for n = 0, 7 do
  for _, f in pairs(machine.ioport.ports[":LINE" .. n].fields) do
    for bit, name in ipairs(rows[n + 1]) do
      if f.mask == 1 << (bit - 1) then matrix[name] = f end
    end
  end
end
local function field(k) return matrix[k] or error("no key " .. k) end

local steps, watched = {}, {}
for line in io.lines(os.getenv("RICK_PLAN")) do
  local w = {}
  for x in line:gsub("#.*", ""):gmatch("%S+") do w[#w + 1] = x end
  if #w > 1 then w[1] = tonumber(w[1]); steps[#steps + 1] = w end
end
local at = 1
local tracing, last_pass, chip, last_ay
local ay_place = 0x40000 + 36 * 0x2000 + (where["ay"] & 0x1fff)     -- page audio
-- T stop NAME: logs the CPU and the slots each time that it runs the first byte of a function
local stops = {}
rick_notifier = emu.add_machine_frame_notifier(function()
  local now = machine.time:as_double()
  if tracing then
    local n = read("passes", 1)
    if n ~= last_pass then
      last_pass = n
      tracing:write(table.concat({n, read("keys", 1), read("rnd_ticks", 4), read("level", 1), read("room", 1),
        read("top", 1), read("px", 1), read("py", 2), read("pvy", 2), read("psprite", 1), read("rnd_seed", 2),
        read("score", 6), read("lives", 1), read("objects", 144), read("enemies", 80)}, " "), "\n")
      tracing:flush()
    end
  end
  while steps[at] and steps[at][1] <= now do
    local s = steps[at]
    at = at + 1
    local ok, e = pcall(function()
      if s[2] == "down" then field(s[3]):set_value(1)
      elseif s[2] == "up" then field(s[3]):clear_value()
      elseif s[2] == "poke" then
        local a = place(s[3]) + tonumber(s[4])
        for b in s[5]:gmatch("%x%x") do ram:write(a, tonumber(b, 16)); a = a + 1 end
        if tracing then tracing:write("poke ", s[3], " ", s[4], " ", s[5], "\n") end
      elseif s[2] == "show" then log:write(string.format("%.2f %s %s\n", now, s[3], read(s[3], tonumber(s[4]))))
      elseif s[2] == "cpu" then
        local mem = cpu.spaces["program"]
        local sp, t = cpu.state["SP"].value, {}
        for n = 0, 9 do t[#t + 1] = string.format("%04x", mem:readv_u16((sp + 2 * n) & 0xffff)) end
        log:write(string.format("%.2f pc %04x sp %04x: %s iff %s\n", now, cpu.state["PC"].value, sp, table.concat(t, " "),
          tostring(cpu.state["IFF1"] and cpu.state["IFF1"].value)))
      elseif s[2] == "page" then
        local b = pinesy.ram_read(0x40000 + tonumber(s[3]) * 0x2000 + tonumber(s[4]), tonumber(s[5]))
        log:write(string.format("%.2f page %s+%s %s\n", now, s[3], s[4], (b:gsub(".", function(c) return string.format("%02x", c:byte()) end))))
      elseif s[2] == "nextreg" then
        local io = cpu.spaces["io"]
        local old = io:read_u8(0x243b)
        io:write_u8(0x243b, tonumber(s[3]))
        io:write_u8(0x253b, tonumber(s[4]))
        io:write_u8(0x243b, old)
      elseif s[2] == "ay" then chip = assert(io.open(os.getenv("RICK_LOG"):gsub("log.txt$", s[3]), "w"))
      elseif s[2] == "stop" then
        local a, seen = where[s[3]], 0
        stops[#stops + 1] = cpu.spaces["program"]:install_read_tap(a, a, "stop" .. #stops, function()
          if cpu.state["PC"].value ~= a then return end
          seen = seen + 1
          if seen > 12 then return end
          local t = {}
          for n = 2, 7 do
            local mem = cpu.spaces["program"]
            t[#t + 1] = string.format("%d:%02x%02x%02x", n, mem:readv_u8(n * 8192 + 0x540), mem:readv_u8(n * 8192 + 0x541), mem:readv_u8(n * 8192 + 0x542))
          end
          log:write(string.format("%.4f %s pc %04x %s\n", machine.time:as_double(), s[3], cpu.state["PC"].value, table.concat(t, " ")))
        end)
      elseif s[2] == "layer2" then pinesy.layer2(s[3])
      elseif s[2] == "regs" then
        local io, t = cpu.spaces["io"], {}
        local old = io:read_u8(0x243b)
        for _, r in ipairs{0x12, 0x14, 0x15, 0x17, 0x42, 0x43, 0x4a, 0x4b, 0x4c, 0x50, 0x52, 0x53, 0x56, 0x57, 0x68, 0x69, 0x6b, 0x6e, 0x6f, 0x70} do
          io:write_u8(0x243b, r)
          t[#t + 1] = string.format("%02x=%02x", r, io:read_u8(0x253b))
        end
        io:write_u8(0x243b, old)
        log:write(string.format("%.2f regs %s\n", now, table.concat(t, " ")))
      elseif s[2] == "snap" then machine.screens[":screen"]:snapshot(s[3] .. ".png"); log:write(string.format("%.2f snap %s\n", now, s[3]))
      elseif s[2] == "trace" then tracing = assert(io.open(os.getenv("RICK_LOG"):gsub("log.txt$", s[3]), "w"))
        last_pass = read("passes", 1)
      elseif s[2] == "watch" then watched[#watched + 1] = {s[3], tonumber(s[4]), ""}
      end
    end)
    if not ok then log:write("error ", tostring(e), "\n") end
  end
  if chip then
    local v = pinesy.ram_read(ay_place, 13):gsub(".", function(c) return string.format("%02x", c:byte()) end)
    if v ~= last_ay then last_ay = v; chip:write(v, "\n"); chip:flush() end
  end
  for _, w in ipairs(watched) do
    local v = read(w[1], w[2])
    if v ~= w[3] then w[3] = v; log:write(string.format("%.3f %s %s\n", now, w[1], v)) end
  end
  log:flush()
end)
