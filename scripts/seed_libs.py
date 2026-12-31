"""Installs CrossPoint's registry libraries from their official GitHub sources.

Used by fetch.sh --github-libs where api.registry.platformio.org is blocked.
Versions come from CrossPoint 2.1.0's platformio.ini; WebSockets 2.7.3 has no tag,
so its commit is used. usage: seed_libs.py LIBDEPS_DIRECTORY"""
import json, pathlib, shutil, subprocess, sys
LIBS = [  # owner, name, version, repo, ref
 ("bblanchon","ArduinoJson","7.4.2","bblanchon/ArduinoJson","v7.4.2"),
 ("greiman","SdFat","2.3.1","greiman/SdFat","2.3.1"),
 ("ricmoo","QRCode","0.0.1","ricmoo/QRCode","v0.0.1"),
 ("bitbank2","PNGdec","1.1.6","bitbank2/PNGdec","1.1.6"),
 ("links2004","WebSockets","2.7.3","Links2004/arduinoWebSockets","1c8b8deaca30b36494a4f6ea4df23ae862b21662"),
 ("wolfssl","Arduino-wolfSSL","5.7.2","wolfSSL/Arduino-wolfSSL","5.7.2"),
 ("h2zero","NimBLE-Arduino","2.5.1","h2zero/NimBLE-Arduino","2.5.1"),
]
dest = pathlib.Path(sys.argv[1]); dest.mkdir(parents=True, exist_ok=True)
for owner,name,ver,repo,ref in LIBS:
    d = dest/name
    if d.exists(): shutil.rmtree(d)
    d.mkdir()
    g = lambda *a: subprocess.run(["git","-C",str(d),*a],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    g("init","-q"); g("fetch","-q","--depth","1",f"https://github.com/{repo}.git",ref); g("checkout","-q","FETCH_HEAD")
    sha = subprocess.check_output(["git","-C",str(d),"rev-parse","HEAD"],text=True).strip()
    shutil.rmtree(d/".git")
    (d/".piopm").write_text(json.dumps({"type":"library","name":name,"version":ver,
      "spec":{"owner":owner,"id":None,"name":name,"requirements":ver,"uri":None}}))
    print(owner,name,ver,sha)
