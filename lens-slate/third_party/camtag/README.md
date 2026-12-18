# CamTag lens data

`data/lensdb.json` and `src/lensdb.h` contain lens data from
**[CamTag](https://github.com/Trunk-Studio-Production/camtag)** by Trunk Studio
Production, distributed under the GNU General Public License v3 (`LICENSE` in
this folder). The values come from the lens makers' own data sheets; see
CamTag's `data/lenses.json` for the sources of every lens.

Converted with `tools/lensdb/build_lensdb.py`, which keeps only the fields the
lens card uses (name, focal length, T-stop, close focus, front diameter,
squeeze). To update, clone CamTag and run:

```
python3 tools/lensdb/build_lensdb.py <camtag>/data/lenses.json <commit>
```
