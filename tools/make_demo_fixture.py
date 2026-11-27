#!/usr/bin/env python3
"""Creates a *fake* Dota 2 install and demo mods for development and screenshots.

Nothing here is real game data: the "game" archive only contains a tiny
npc_heroes.txt and dummy files so the app's detection, hero list, VPK tools
and compatibility checks can be exercised without Dota 2.

Usage: make_demo_fixture.py <output-dir>
  <out>/steam/steamapps/common/dota 2 beta/...   fake game
  <out>/mods/<name>/mod.json ...                  demo mods to import
"""
import hashlib, json, os, struct, sys, zlib

def vpk_write(path, files):
    groups = {}
    for p, data in files.items():
        d, _, f = p.rpartition('/')
        stem, dot, ext = f.rpartition('.')
        if not dot: stem, ext = f, ' '
        groups.setdefault(ext, {}).setdefault(d or ' ', {})[stem] = p
    tree, blob = bytearray(), bytearray()
    for ext in sorted(groups):
        tree += ext.encode() + b'\0'
        for d in sorted(groups[ext]):
            tree += d.encode() + b'\0'
            for stem in sorted(groups[ext][d]):
                data = files[groups[ext][d][stem]]
                tree += stem.encode() + b'\0'
                tree += struct.pack('<IHHIIH', zlib.crc32(data) & 0xffffffff, 0, 0x7fff, len(blob), len(data), 0xffff)
                blob += data
            tree += b'\0'
        tree += b'\0'
    tree += b'\0'
    out = struct.pack('<7I', 0x55aa1234, 2, len(tree), len(blob), 0, 48, 0) + tree + blob
    out += hashlib.md5(tree).digest() + hashlib.md5(b'').digest()
    out += hashlib.md5(out).digest()
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'wb').write(out)

HEROES = [("antimage", "Anti-Mage", "AGILITY", "Carry,Escape,Nuker"),
          ("axe", "Axe", "STRENGTH", "Initiator,Durable,Disabler"),
          ("crystal_maiden", "Crystal Maiden", "INTELLECT", "Support,Disabler,Nuker"),
          ("juggernaut", "Juggernaut", "AGILITY", "Carry,Pusher,Escape"),
          ("pudge", "Pudge", "STRENGTH", "Disabler,Initiator,Durable"),
          ("invoker", "Invoker", "ALL", "Carry,Nuker,Disabler"),
          ("lina", "Lina", "INTELLECT", "Support,Carry,Nuker"),
          ("phantom_assassin", "Phantom Assassin", "AGILITY", "Carry,Escape")]

def preview(path, title, hue, variant=0):
    from PIL import Image, ImageDraw, ImageFilter
    w, h = 960, 540
    img = Image.new('RGB', (w, h))
    d = ImageDraw.Draw(img)
    import colorsys
    for y in range(h):
        r, g, b = colorsys.hsv_to_rgb(((hue + y / h * 0.08) % 1.0), 0.55 + 0.2 * variant, 0.25 + 0.35 * (1 - y / h))
        d.line([(0, y), (w, y)], fill=(int(r * 255), int(g * 255), int(b * 255)))
    for i in range(14 + variant * 20):
        x = (i * 137 + variant * 53) % w
        y = (i * 89) % h
        rr = 30 + (i * 7) % 60
        d.ellipse([x - rr, y - rr, x + rr, y + rr], outline=(255, 255, 255, 60), width=2)
    img = img.filter(ImageFilter.GaussianBlur(1.2))
    d = ImageDraw.Draw(img)
    d.rectangle([0, h - 70, w, h], fill=(0, 0, 0))
    d.text((24, h - 52), title + ("  [modified]" if variant else "  [original]"), fill=(255, 255, 255))
    d.text((24, 20), "DEMO PREVIEW - generated placeholder art", fill=(255, 255, 255))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)

def mod(root, folder, manifest, files, hue):
    base = os.path.join(root, 'mods', folder)
    for p, data in files.items():
        fp = os.path.join(base, 'content', p)
        os.makedirs(os.path.dirname(fp), exist_ok=True)
        open(fp, 'wb').write(data)
    preview(os.path.join(base, 'preview', 'before.png'), manifest['name'], hue, 0)
    preview(os.path.join(base, 'preview', 'after.png'), manifest['name'], hue + 0.3, 1)
    manifest.setdefault('previews', {'images': ['preview/after.png'], 'before': 'preview/before.png', 'after': 'preview/after.png'})
    open(os.path.join(base, 'mod.json'), 'w').write(json.dumps(manifest, indent=2))

def main(out):
    game = os.path.join(out, 'steam', 'steamapps', 'common', 'dota 2 beta', 'game', 'dota')
    os.makedirs(os.path.join(game, 'cfg'), exist_ok=True)
    open(os.path.join(game, 'steam.inf'), 'w').write("ClientVersion=6620\nPatchVersion=7.39\nSourceRevision=10000000\n")
    open(os.path.join(out, 'steam', 'steamapps', 'appmanifest_570.acf'), 'w').write('"AppState"\n{\n\t"appid"\t\t"570"\n\t"buildid"\t\t"20000000"\n}\n')
    open(os.path.join(game, 'gameinfo.gi'), 'w').write('"GameInfo"\n{\n\tFileSystem\n\t{\n\t\tSearchPaths\n\t\t{\n\t\t\tGame\tdota\n\t\t\tGame\tcore\n\t\t}\n\t}\n}\n')
    open(os.path.join(game, 'cfg', 'video.txt'), 'w').write('"config"\n{\n\t"setting.defaultres"\t\t"1920"\n\t"setting.defaultresheight"\t\t"1080"\n\t"setting.fullscreen"\t\t"0"\n\t"setting.nowindowborder"\t\t"1"\n\t"setting.mat_vsync"\t\t"1"\n}\n')
    npc = '"DOTAHeroes"\n{\n\t"npc_dota_hero_base"\n\t{\n\t}\n'
    for s, n, a, r in HEROES:
        npc += '\t"npc_dota_hero_%s"\n\t{\n\t\t"workshop_guide_name"\t"%s"\n\t\t"AttributePrimary"\t"DOTA_ATTRIBUTE_%s"\n\t\t"Role"\t"%s"\n\t}\n' % (s, n, a, r)
    npc += '}\n'
    gfiles = {'scripts/npc/npc_heroes.txt': npc.encode()}
    for s, *_ in HEROES:
        gfiles['models/heroes/%s/%s.vmdl_c' % (s, s)] = os.urandom(256)
        gfiles['materials/models/heroes/%s/%s_color.vtex_c' % (s, s)] = os.urandom(128)
    for p in ['particles/rain_fx/econ_weather_rain.vpcf_c', 'particles/snow_fx/econ_weather_snow.vpcf_c',
              'materials/terrain/radiant_grass.vmat_c', 'sounds/vo/announcer/announcer_begin.vsnd_c',
              'models/courier/donkey/donkey.vmdl_c']:
        gfiles[p] = os.urandom(200)
    vpk_write(os.path.join(game, 'pak01_dir.vpk'), gfiles)

    common = {'author': 'Demo', 'tags': ['demo']}
    mod(out, 'juggernaut-blade', dict(common, id='demo.juggernaut-blade', name='Ember Blade (demo)', version='1.2.0', category='weapon',
        hero='juggernaut', gameVersion='6620', description='Demo weapon replacement for Juggernaut with glowing ember trails.'),
        {'models/heroes/juggernaut/juggernaut.vmdl_c': os.urandom(300), 'materials/models/heroes/juggernaut/juggernaut_color.vtex_c': os.urandom(200)}, 0.02)
    mod(out, 'cm-frost', dict(common, id='demo.cm-frost', name='Frost Queen Persona (demo)', version='2.0.0', category='persona',
        hero='crystal_maiden', gameVersion='6610', description='Demo persona for Crystal Maiden. Made for an older game version.'),
        {'models/heroes/crystal_maiden/crystal_maiden.vmdl_c': os.urandom(300)}, 0.55)
    mod(out, 'rain', dict(common, id='demo.rain', name='Heavy Rain (demo)', version='1.0.0', category='weather', gameVersion='6620',
        description='Demo weather effect: dense rain with puddle reflections.'),
        {'particles/rain_fx/econ_weather_rain.vpcf_c': os.urandom(256)}, 0.6)
    mod(out, 'rain-hd', dict(common, id='demo.rain-hd', name='Rain HD (demo)', version='1.0.0', category='weather', gameVersion='6620',
        description='Demo: overlaps with Heavy Rain to show conflict detection.', conflicts=[]),
        {'particles/rain_fx/econ_weather_rain.vpcf_c': os.urandom(256)}, 0.62)
    mod(out, 'autumn', dict(common, id='demo.autumn-terrain', name='Autumn Valley (demo)', version='1.1.0', category='terrain', gameVersion='6620',
        description='Demo terrain recolor with autumn foliage.', dependencies=[{'id': 'demo.shared-materials', 'minVersion': '1.0.0'}]),
        {'materials/terrain/radiant_grass.vmat_c': os.urandom(256)}, 0.08)
    mod(out, 'unsafe', dict(common, id='demo.unlocker', name='All Items Unlocker (demo)', version='0.9.0', category='other', gameVersion='6620',
        description='Demo of an UNSAFE mod: replaces the item schema. The checker flags this.'),
        {'scripts/items/items_game.txt': b'"items_game" { }'}, 0.95)
    mod(out, 'courier', dict(common, id='demo.donkey-gold', name='Golden Donkey (demo)', version='1.0.0', category='courier', gameVersion='6620',
        description='Demo courier recolor.'),
        {'models/courier/donkey/donkey.vmdl_c': os.urandom(300)}, 0.13)
    mod(out, 'announcer', dict(common, id='demo.announcer', name='Retro Announcer (demo)', version='1.0.0', category='announcer',
        description='Demo announcer pack without a target game version.'),
        {'sounds/vo/announcer/announcer_begin.vsnd_c': os.urandom(300)}, 0.75)
    print(os.path.join(out, 'steam', 'steamapps', 'common', 'dota 2 beta'))

if __name__ == '__main__':
    main(sys.argv[1])
