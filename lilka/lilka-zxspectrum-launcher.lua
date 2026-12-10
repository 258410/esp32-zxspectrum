local FIRMWARE_PATH = "/sd/lilka-zxspectrum/lilka-zxspectrum.bin"
local GAMES_PATH = "/sd/lilka-zxspectrum/z80"
local SELECTION_PATH = "/sd/lilka-zxspectrum/selected-game.txt"

local BLACK = display.color565(0, 0, 0)
local WHITE = display.color565(255, 255, 255)
local GRAY = display.color565(130, 130, 130)
local CYAN = display.color565(0, 220, 220)

local function draw_message(title, lines)
    display.fill_screen(BLACK)
    display.set_font("10x20")
    display.set_text_color(CYAN)
    display.set_cursor(12, 28)
    display.print(title)

    display.set_font("6x13")
    display.set_text_color(WHITE)
    for i, line in ipairs(lines) do
        display.set_cursor(12, 64 + (i - 1) * 20)
        display.print(line)
    end
    display.set_text_color(GRAY)
    display.set_cursor(12, display.height - 14)
    display.print("B: exit")
    display.set_text_bound(0, 0, display.width, display.height)
    display.queue_draw()
end

local function wait_for_b()
    while true do
        if controller.get_state().b.just_pressed then
            return
        end
        util.sleep(0.03)
    end
end

local function visible_rows()
    local rows = math.floor((display.height - 100) / 22)
    if rows < 1 then
        rows = 1
    end
    return rows
end

local function file_exists(path)
    local ok, file = pcall(fs.open, path, "r")
    if not ok or not file then
        return false
    end

    local exists_ok, exists = pcall(function() return file:exists() end)
    file = nil
    collectgarbage("collect")
    return exists_ok and exists
end

local function list_games()
    local ok, entries = pcall(fs.ls, GAMES_PATH)
    if not ok or type(entries) ~= "table" then
        return nil, ok and "Game folder is unavailable" or tostring(entries)
    end

    local games = {}
    for _, name in ipairs(entries) do
        if type(name) == "string"
            and not name:find("/", 1, true)
            and not name:find("\\", 1, true)
            and string.lower(name:match("%.([^%.]+)$") or "") == "z80" then
            table.insert(games, name)
        end
    end
    table.sort(games, function(a, b)
        return string.lower(a) < string.lower(b)
    end)
    return games
end

local function draw_games(games, cursor, first)
    display.fill_screen(BLACK)
    display.set_font("10x20")
    display.set_text_color(CYAN)
    display.set_cursor(12, 28)
    display.print("Choose a .z80 game")

    display.set_font("6x13")
    display.set_text_color(GRAY)
    display.set_cursor(12, 48)
    display.print(GAMES_PATH)

    local rows = visible_rows()
    for row = 1, rows do
        local index = first + row - 1
        local name = games[index]
        if name then
            local y = 76 + (row - 1) * 22
            local selected = index == cursor
            display.set_font("6x13")
            display.set_text_color(selected and WHITE or GRAY)
            display.set_text_bound(12, y - 14, display.width - 24, 20)
            display.set_cursor(12, y)
            display.print((selected and "> " or "  ") .. name)
        end
    end

    display.set_font("6x13")
    display.set_text_color(WHITE)
    display.set_cursor(12, display.height - 14)
    display.print("A: play   B: exit")
    display.set_text_bound(0, 0, display.width, display.height)
    display.queue_draw()
end

local function save_selection(name)
    local ok, file = pcall(fs.open, SELECTION_PATH, "w")
    if not ok or not file then
        return false, "Cannot write game selection"
    end

    local write_ok, write_result = pcall(function()
        return file:write(name)
    end)
    file = nil
    collectgarbage("collect")
    if not write_ok or write_result == false then
        pcall(fs.remove, SELECTION_PATH)
        return false, "Cannot save game selection"
    end
    return true
end

if not file_exists(FIRMWARE_PATH) then
    draw_message("Firmware not found", {FIRMWARE_PATH})
    wait_for_b()
    util.exit()
end

local games, list_error = list_games()
if not games then
    draw_message("Cannot list games", {list_error})
    wait_for_b()
    util.exit()
end
if #games == 0 then
    draw_message("No .z80 games found", {"Copy games to:", GAMES_PATH})
    wait_for_b()
    util.exit()
end

local cursor = 1
local first = 1
local rows = visible_rows()

while true do
    draw_games(games, cursor, first)
    local state = controller.get_state()

    if state.up.just_pressed then
        cursor = cursor > 1 and cursor - 1 or #games
    elseif state.down.just_pressed then
        cursor = cursor < #games and cursor + 1 or 1
    elseif state.b.just_pressed then
        util.exit()
    elseif state.a.just_pressed then
        local saved, save_error = save_selection(games[cursor])
        if not saved then
            draw_message("Launch failed", {save_error})
            wait_for_b()
        else
            local launch_ok, launch_error = pcall(util.multiboot, FIRMWARE_PATH)
            pcall(fs.remove, SELECTION_PATH)
            if launch_ok then
                launch_error = "Multiboot returned without reboot"
            end
            draw_message("Launch failed", {tostring(launch_error)})
            wait_for_b()
        end
    end

    if cursor < first then
        first = cursor
    elseif cursor >= first + rows then
        first = cursor - rows + 1
    end
    util.sleep(0.03)
end
