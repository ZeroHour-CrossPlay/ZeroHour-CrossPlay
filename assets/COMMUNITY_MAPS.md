# Community maps

These maps come with the game and appear in the list of official maps. They were made by players of the Zero Hour community, and all credit belongs to the people named below. Many of them won the yearly World Builder contests (WBC) of Community Outpost and Instant-Shock.

The maps marked "Pack" come from the GenPatcher Community Map Pack, put together by [Legionnaire](https://legi.cc/genpatcher/). The maps marked "Ranked" come from [TheSuperHackers/GeneralsRankedMaps](https://github.com/TheSuperHackers/GeneralsRankedMaps). The maps were not changed, only the version and contest tags were left out of the file names.

If you made one of these maps and want it removed or credited differently, please [open an issue](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/issues) or write to zerohour-crossplay@tigerware.eu.

| Map | Players | Made by | Contest | Source |
|---|---|---|---|---|
| Arctic Lagoon | 2 | Relax & Jundiyy |  | Ranked, v2 |
| Natural Threats | 2 | ReLaX & Agent21 |  | Ranked, v4 |
| Snowy Drought | 2 | Air-Z, Jundiyy & Specovik |  | Ranked, v5 |
| City Under Fire | 3 | Pullover-Jonny, edited by \`Legionnaire |  | Pack, v2 |
| Conflict in the Mediterranean | 3 | Justice | 2021 | Pack |
| Radiation Ultima | 3 | Adriane \[Deathscythe\] | 2021 | Pack |
| Sand Islands | 3 | Lion, overhauled by TKLyo |  | Pack, v5 |
| Alterac Pass | 4 | TimberOwl |  | Ranked, v1 |
| Aztec Empire | 4 | -TanSo- |  | Ranked, v1 |
| District 10 | 4 | -TanSo- |  | Ranked, v1 |
| Freezing Bursa | 4 | TimberOwl |  | Ranked, v1 |
| Frontier Rails | 4 | Newgate | 2022 | Pack, v2 |
| Green Goon | 4 | 3CG | 2022 | Pack |
| Morning Dew | 4 | -TanSo- |  | Ranked, v1 |
| Naval Base Mabuhay | 4 | Adriane \[Deathscythe\] | 2022 | Pack |
| Spiders Island | 4 | NoMerciBKK |  | Ranked, v1 |
| Tournament D | 4 | Newgate |  | Ranked, v1 |
| Tournament Spaceship | 4 | sgor00 | 2022 | Pack |
| Allstars | 5 | -TanSo-\[-AnThRaX-\] |  | Pack, v3 |
| At Doom's Gate | 5 | sgor00 | 2023 | Pack |
| Chunk Island | 5 | James G | 2023 | Pack |
| Echo Isle | 5 | TKLyo | 2023 | Pack |
| Sylt | 5 | -TanSo-\[-AnThRaX-\] |  | Pack, v5 |
| Taal Lake | 5 | Adriane \[Deathscythe\] | 2023 | Pack |
| Volcano Rush | 5 | TKLyo | 2020 | Pack, v3 |
| Coastal Shock | 6 | TKLyo | 2023 | Pack |
| Coral Islands | 6 | El Chapo | 2020 | Pack |
| Fertile Lowlands | 6 | cetx |  | Pack, v2 |
| Glacier 6 | 6 | 3CG | 2023 | Pack |
| Instant-Shock Arena | 6 | \`Legionnaire |  | Pack, v2 |
| Naval Port Reyes | 6 | Adriane \[Deathscythe\] | 2020 | Pack, v4 |
| Pagasa Fortress | 6 | Adriane \[Deathscythe\] | 2023 | Pack |
| Taiga Terror | 6 | -TanSo-\[-AnThRaX-\] |  | Pack |
| Ancient Keep | 7 | sgor00 | 2021 | Pack |
| Purple Hearts | 7 | Adriane \[Deathscythe\] | 2021 | Pack |
| Storming Harvest | 7 | -TanSo-\[-AnThRaX-\] | 2021 | Pack, v2 |
| Swamp Assault | 7 | -TanSo- | 2021 | Pack, v3 |
| Twenty4Seven | 7 | 3CG | 2021 | Pack |
| Wheel of Death | 7 | James G. |  | Pack, v5 |
| Forgotten Valley | 8 | TKLyo | 2022 | Pack |
| Han Dynasty | 8 | TKLyo |  | Pack, v3 |
| Mt Pinatubo | 8 | Adriane \[Deathscythe\] | 2022 | Pack |
| Rain Forests | 8 | Libya - AlseeAns |  | Pack, v1 |
| Thy Kingdom Lagoon | 8 | TKLyo | 2022 | Pack |

## Adding a map

1. Put the map into `generalsx-big/Maps/<Name>/`, with `<Name>.map` and `<Name>.tga` named like the folder.
2. Copy the `Maps` folder next to a game executable and start it with `-buildmapcache`. The game writes `Maps/MapCache.ini` and quits.
3. Take the entries of the community maps over into `generalsx-big/Maps/CommunityMapCache.ini` and add `isCommunityMap = yes` and `displayName = <Name>` to each of them. Like in the first line of an entry, characters other than letters and digits are written as `_` and their hexadecimal code. The game doesn't list a map without an entry.
