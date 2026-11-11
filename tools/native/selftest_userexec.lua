-- WTO-SELFTEST (workstream W6, stage A). Temporary file, placed and removed by tools\native\install.ps1.
-- Runs from basis\autoexec.lua at game start and reports whether the io and loadlib libraries are available.

local function describe()
	local t = {}
	table.insert(t, "version=" .. tostring(_VERSION))
	table.insert(t, "io=" .. type(io))
	table.insert(t, "os=" .. type(os))
	table.insert(t, "loadlib=" .. type(loadlib))
	table.insert(t, "debug=" .. type(debug))
	table.insert(t, "game=" .. type(game))
	table.insert(t, "console=" .. type(console))
	return table.concat(t, " ")
end

local line = "[selftest] " .. describe()

if (type(console) == "table" and type(console.log) == "function") then
	console.log(line)
end

if (type(io) == "table" and type(io.open) == "function") then
	local f, err = io.open("wto_log.txt", "a")
	if (f ~= nil) then
		local stamp = ""
		if (type(os) == "table" and type(os.date) == "function") then
			stamp = os.date("%Y-%m-%d %H:%M:%S") .. " "
		end
		f:write(stamp .. line .. "\n")

		-- wto.dll: load it and report its status
		if (type(loadlib) == "function") then
			local open, lerr = loadlib("bin/outrelease/wto.dll", "wto_open")
			if (open == nil) then
				f:write(stamp .. "[selftest] loadlib failed: " .. tostring(lerr) .. "\n")
			else
				open()
				if (type(wto) == "table") then
					local ok, reason, version = wto.status()
					f:write(stamp .. "[selftest] wto.dll " .. tostring(version) .. " engine=" .. tostring(ok) .. " (" .. tostring(reason) .. ")\n")
					wto.log("hello from Lua")
				else
					f:write(stamp .. "[selftest] wto_open ran but the wto table is missing\n")
				end
			end
		end

		f:close()
	elseif (type(console) == "table" and type(console.log) == "function") then
		console.log("[selftest] io.open failed: " .. tostring(err))
	end
end

-- for the --loadtm debug entry of autoexec.lua: which mission shop to fill
missionName = missionName or "mission_camp"

-- windowed mode for UI tests driven by uitest.ps1
console.setvar("render.mode.windowed", true)
