-- Lua 5.0. Simulate autoexec's final branch and yield at every frame wait.
local script = "tools/native/benchmark.lua"
local cmd, tick, loaded, menu, exited, logos
local positions = {}
local promptArmed
local realTime = os.time
os.time = function() return math.floor(tick / 25) end
local function logo() logos = logos + 1 end
console = {
    getCommandLine = function() return cmd end,
    waitFrames = function(n)
        assert(n > 0 and not exited)
        tick = tick + n
        coroutine.yield()
    end
}
game = {
    enterLogoVideo = logo,
    enterMainMenu = function()
        assert(game.enterLogoVideo == logo and not menu)
        menu = tick
    end,
    loadSavedGame = function(name)
        assert(name == "12_01" and menu and tick > menu and not loaded and promptArmed)
        loaded = tick
    end,
    setCameraPos = function(x, y)
        assert(loaded and tick > loaded and not exited)
        table.insert(positions, {x, y, tick})
    end,
    exit = function()
        assert(not exited)
        exited = tick
    end
}
wto = {
    status = function() return true end,
    benchmarkLoad = function()
        assert(menu and tick > menu and not loaded and not promptArmed)
        promptArmed = true
        return true
    end,
    airClock = function()
        if not loaded or tick <= loaded + 5 then return nil end
        return 548 + (tick - loaded - 5) / 20, 1
    end,
    log = function(text) assert(type(text) == "string") end
}

tick, logos = 0, 0
for _, args in ipairs({"Warfare.exe", "Warfare.exe --wtobenchmark", "Warfare.exe --loadgm"}) do
    cmd = args
    dofile(script)
    assert(game.enterLogoVideo == logo and not menu and not loaded and not exited)
end
cmd = "Warfare.exe --wtobench"
local native = wto
wto = nil
dofile(script)
assert(game.enterLogoVideo == logo)
wto = {status = function() return false end}
dofile(script)
assert(game.enterLogoVideo == logo)
wto = native
local function simulate(clock, source)
    promptArmed = nil
    tick, logos, loaded, menu, exited, positions = 0, 0, nil, nil, nil, {}
    wto.airClock = clock
    if source then assert(loadstring(source))() else dofile(script) end
    assert(game.enterLogoVideo ~= logo and not menu)
    local run = coroutine.create(function() game.enterLogoVideo() end)
    while coroutine.status(run) ~= "dead" do
        local ok, err = coroutine.resume(run)
        assert(ok, tostring(err))
        assert(tick < 20000)
    end
    assert(game.enterLogoVideo == logo)
end
local clock = wto.airClock
local confirm = wto.benchmarkLoad
wto.benchmarkLoad = nil
simulate(clock)
assert(exited and not loaded and not promptArmed)
wto.benchmarkLoad = confirm
simulate(function() return 1, 1 end)
assert(menu and not loaded and not exited and not promptArmed)
simulate(function() return nil end)
assert(loaded and not exited and table.getn(positions) == 0)
assert(tick - loaded >= 240 * 25 - 25)
simulate(function() if loaded and tick - loaded >= 5000 then return (tick-loaded-5000)/20, 1 end end)
assert(loaded and exited and table.getn(positions) == 3)
simulate(function() if loaded then return 1, 2 end end)
assert(loaded and not exited and table.getn(positions) == 0)
simulate(function() if loaded then return 400 - (tick - loaded) / 20, 1 end end)
assert(loaded and not exited and table.getn(positions) == 1)
simulate(function() if loaded and tick == loaded + 5 then return 2, 1 end end)
assert(loaded and not exited and table.getn(positions) == 1)
simulate(clock)
assert(menu and loaded and exited and logos == 0)
local a, b, c = positions[1], positions[2], positions[3]
assert(table.getn(positions) == 3)
assert(a[1] == 265.66 and a[2] == 505.74 and b[1] == 518.23 and b[2] == 138.98)
assert(c[1] == a[1] and c[2] == a[2] and a[3] < b[3] and b[3] < c[3] and c[3] < exited)
assert(b[3] - a[3] == 42 * 20 and c[3] - b[3] == 42 * 20 and exited - c[3] == 42 * 20)
game.enterLogoVideo()
assert(logos == 1)
local input = assert(io.open(script, "r"))
local source = input:read("*a")
input:close()
local zooms = 0
game.setCameraProperties = function(low, high)
    assert(low >= 200 and high <= 400 and high == low + 10)
    zooms = zooms + 1
end
simulate(clock, (string.gsub(source, "false, false,", "true, false,")))
assert(exited and zooms == 42 * 20 * 3 and table.getn(positions) == zooms)
assert(positions[421][1] - positions[1][1] > 79)
local loads = 0
game.loadSavedGame = function(name)
    assert(name == "4_10" and promptArmed and loads < 2)
    promptArmed = nil
    loads = loads + 1
    loaded = tick
end
wto.benchmarkLoad = function()
    assert(not promptArmed)
    promptArmed = true
    return true
end
simulate(function()
    if loaded then
        if loads == 2 and tick <= loaded + 10 then return 13, 1 end
        return (tick-loaded)/20, loads
    end
end, (string.gsub(source, 'false, false, "12_01"', 'false, true, "4_10"')))
assert(loads == 2 and exited and exited - loaded >= 35*20 and table.getn(positions) == 0)
os.time = realTime
print("benchmark OK")
