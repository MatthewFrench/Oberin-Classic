# GM commands

Staff commands are entered in chat. Availability depends on your staff rank. Use `/help` in-game for a quick reference.

## How command types work

- Direct command: Executes immediately when entered (example: `/users`).
- Target command: Puts you in targeting mode. After typing it, click the target creature/player (example: `/kick` then click player).
- Jump alias: Locations configured in `Server Settings` provide shortcuts such as `/dorm` and `/forest`.

## Player Assistance and Moderation

| Command | Example | What it does |
| --- | --- | --- |
| `/help` | `/help` | Non-GM: sends a help request to available staff. GM: shows GM command help text. |
| `/activate` (target) | `/activate` then click player | Clears Demo state for the selected player. |
| `/tname` | `/tname oldname/NewTempName` | Sets temporary visible player name. |
| `/pname` | `/pname oldname/NewPermName` | Permanently renames account/player file. |
| `/title` | `/title oldname/Dragon Scholar` | Sets custom title text. |
| `/aka` (target) | `/aka` then click player | Shows account/alias info (GM utility). |
| `/ip` (target) | `/ip` then click player | Shows player IP to authorized staff. |
| `/mute` / `/unmute` (target) | `/mute` then click player | Toggles a player's ability to talk/cast. |
| `/kick` (target) | `/kick` then click player | Disconnects selected player. |
| `/ban` (target) | `/ban` then click player | Bans selected player (developer-level permission). |
| `/jail` (target) | `/jail` then click player | Sends selected player to jail flow. |
| `/pit` (target) | `/pit` then click player | Pits selected player. |
| `/home` (target) | `/home` then click player | Sends selected player home. |
| `/reset` (target) | `/reset` then click player | Resets selected player state. |
| `/res` / `/kill` (target) | `/res` then click | Resurrects/kills selected target. |
| `/skills` (target) | `/skills` then click player | Dumps selected player's skills to your text log. |
| `/class` (target) | `/class` then click player | Dumps selected player's class. |
| `/inv` / `/showbank` (target) | `/inv` then click player | Dumps target inventory/bank to your text log. |
| `/skilloff` / `/skillon` (target) | `/skilloff` then click player | Disables/enables skill gain for target. |
| `/makegood` / `/makeevil` / `/makeneutral` (target) | `/makegood` then click player | Forces alignment/category state. |

## Movement and RTQ Control

| Command | Example | What it does |
| --- | --- | --- |
| `/go` | `/go 1932 1715` | Teleports you to explicit map coordinates. |
| `/gonorth` `/goeast` `/gosouth` `/gowest` | `/gonorth` | Directional GM teleport helpers. |
| `#gmjump` aliases | `/dorm`, `/ekeep`, `/forest` | Teleports to alias coordinates defined in `Server Settings`. |
| `/meet` | `/meet PlayerName` | Teleports you near a named player. |
| `/meet next` `/meet last` | `/meet next` | Cycles you through online players. |
| `/summon` | `/summon PlayerName` | Summons a player to you. |
| `/return` | `/return PlayerName` | Returns a previously summoned player. |
| `/tmeet` | `/tmeet PlayerName` | Teleport-meet helper variant. |

## Spawning and World Edits

| Command | Example | What it does |
| --- | --- | --- |
| `/spawn` | `/spawn 134 3` | Spawns normal items (standard durability rules). |
| `/gmspawn` | `/gmspawn 134 3` | Spawns GM-grade items (GM durability path). |
| `/creature` | `/creature 58 5` | Spawns creatures near your position. |
| `/banish` | `/banish 8` | Banishes nearby non-human, non-NPC, non-pet creatures in radius. |
| `/npc` | `/npc 2,1` | Spawns an NPC type/sex combination. |
| `/drop` | `/drop 30` | Spawns/clears container type at your tile (`0` clears existing). |
| `/decay` | `/decay 120` | Sets decay timer (hours) on current container/tracks (`0` = never). |
| `/lock` | `/lock 15` | Sets container lock value (`0` unlocks). |
| `/trap` | `/trap 80` | Sets container trap strength (`0` clears trap). |
| `/prop` | `/prop 974` | Drops a whitelisted GM prop at your tile. |
| `/tracks` | `/tracks 4` | Creates track type at your tile. |
| `/clear` | `/clear` | Clears FX and container/tracks at current tile. |

## Guild Hall Build Commands

| Command | Example | What it does |
| --- | --- | --- |
| `/hchest` | `/hchest` | Adds a guild hall chest at current hall tile. |
| `/hextra` | `/hextra 2` | Adds hall extra (`1` forge variant, `2` chess table, `3` alternate forge). |
| `/hclear` | `/hclear` | Clears hall extra at current tile. |
| `/hguild` | `/hguild MyGuild` | Sends hall guild tag/update. |

## GM Status Toggles and Utilities

| Command | Example | What it does |
| --- | --- | --- |
| `/stealth on/off` | `/stealth on` | Toggle staff stealth state. |
| `/notrack on/off` | `/notrack on` | Toggle track suppression for eligible staff. |
| `/autolock on/off` | `/autolock on` | Toggle auto-lock behavior. |
| `/godmode on/off` | `/godmode on` | Toggle invulnerability. |
| `/nodeath on/off` | `/nodeath on` | Prevent death state. |
| `/poisonImmunity on/off` | `/poisonImmunity on` | Toggle poison immunity. |
| `/attackable on/off` | `/attackable off` | Whether creatures can attack you. |
| `/info` | `/info` | Dumps container/tracks metadata at your tile. |
| `/fx` | `/fx` | Shows FX ID at your tile. |
| `/users` | `/users` | Lists online users and count. |
| `/status` | `/status` | Shows server build/date-time info. |
| `/pos` | `/pos` | Shows your row/col and terrain tile ID. |

## Server and Data Reload Commands

These commands apply immediately. Back up the world before changing server data.

| Command | Example | What it does |
| --- | --- | --- |
| `/reload weapons` | `/reload weapons` | Reload weapon settings file. |
| `/reload items` | `/reload items` | Reload item settings and shop pricing. |
| `/reload banks` | `/reload banks` | Reload bank settings. |
| `/reload temples` | `/reload temples` | Reload temple settings. |
| `/reload portals` | `/reload portals` | Reload portal settings. |
| `/reload stables` | `/reload stables` | Reload stable settings. |
| `/reload shops` | `/reload shops` | Reload shop settings. |
| `/reload creatures` | `/reload creatures` | Reload creature definitions. |
| `/reload lighting areas` | `/reload lighting areas` | Reload lighting area data. |
| `/reload npcs` | `/reload npcs` | Clear and reload NPC settings. |
| `/reload ban` | `/reload ban` | Reload ban file. |
| `/reload jumps` | `/reload jumps` | Reload jump/ladder settings. |
| `/reload gm` | `/reload gm` | Reload GM settings (`#gmjump` list). |
| `/reload map` | `/reload map` | Reload world map data and guild halls. |

## Character Creator and Staff Channels

| Command | Example | What it does |
| --- | --- | --- |
| `/ccon` | `/ccon` | Turns Character Creator on (if permitted). |
| `/ccoff` | `/ccoff` | Turns Character Creator off (if permitted). |
| `>` (GM channel) | `>Need backup at /dorm` | Sends text to GM/staff channel only. |

## Operational Notes

- Use `/pname` sparingly; it changes account-level identity.
- Prefer `/tname` for temporary roleplay or short-lived support labels.
- For events, configure reusable location aliases in `Server Settings` and reload them with `/reload gm`.
- If a command appears to do nothing, check permission rank/category first.
