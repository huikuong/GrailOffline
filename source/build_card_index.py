"""Index the original Workshop sheets and the additional verified hero printings."""

import argparse
from collections import Counter
import json
from pathlib import Path
import re
from urllib.parse import urlsplit


BASIC = (
    (1, 500, 505, "中毒"),
    (2, 463, 468, "虚弱"),
    (3, 453, 462, "圣盾"),
    (4, 506, 511, "魔弹"),
    (5, 436, 446, "圣光"),
    (6, 300, 320, "风神斩"),
    (7, 342, 362, "水涟斩"),
    (9, 321, 341, "地裂斩"),
    (10, 415, 435, "雷光斩"),
    (11, 447, 452, "暗灭"),
)
FIRE = (8, "火焰斩")
ROLE_NAMES = (
    "", "风之剑圣", "狂战士", "神箭手", "封印师", "暗杀者", "圣女",
    "守护天使", "魔法少女", "魔剑士", "圣枪骑士", "元素师", "冒险家",
    "瘟疫法师", "仲裁者", "神官", "祈祷师", "贤者", "灵符师", "剑帝",
    "格斗家", "勇者", "灵魂术士", "血之巫女", "蝶舞者", "女武神",
    "魔弓", "英灵人形", "红莲骑士", "魔枪", "苍炎魔女", "吟游诗人",
    "精灵射手", "阴阳师", "血色剑灵", "月之女神", "兽灵武士", "圣弓",
)
EXPANSION_NAMES = (
    "星纹师", "驱魔者", "大司祭", "咒术师", "皇家侍卫", "暗之王女",
    "天马骑士", "游侠", "血天使", "炼金术士", "圣堂刺客", "占星家",
)


def base_name(mod_id):
    if 363 <= mod_id <= 368 or 400 <= mod_id <= 414:
        return FIRE
    return next((kind, label) for kind, low, high, label in BASIC if low <= mod_id <= high)


def read_mod(mods):
    path = mods / "Workshop" / "2166943225.json"
    return json.loads(path.read_text(encoding="utf-8-sig"))["ObjectStates"]


def selected_deck(mod_objects, guid):
    return next(deck for deck in mod_objects if deck["GUID"] == guid)


def image_cache(mods):
    result = {}
    for path in sorted((mods / "Images").iterdir()):
        stem_end = path.stem[-40:]
        if path.suffix.lower() in {".png", ".jpg", ".jpeg"} and re.fullmatch("[0-9a-fA-F]{40}", stem_end):
            result[stem_end.lower()] = path.name
    return result


def make_rows(mods):
    decks = read_mod(mods)
    images = image_cache(mods)
    deck_specs = [
        ("basic", "4f0950", lambda card: base_name(card["CardID"])),
        ("hero", "f1ccde", lambda card: (ROLE_NAMES.index(card["Nickname"]), card["Nickname"])),
        ("special", "b3f33d", lambda card: (0, card["Nickname"])),
        ("expansion", "c52c51", lambda card: (0, EXPANSION_NAMES[card["CardID"] - 1600])),
    ]
    for group, guid, classify in deck_specs:
        deck = selected_deck(decks, guid)
        cards = sorted((card for card in deck["ContainedObjects"] if "CardID" in card), key=lambda card: card["CardID"])
        for card in cards:
            mod_id = card["CardID"]
            engine_key, label = classify(card)
            tile = mod_id % 100
            atlas = deck["CustomDeck"][str(mod_id // 100)]
            columns, rows = atlas["NumWidth"], atlas["NumHeight"]
            if tile >= columns * rows:
                raise ValueError(f"Card is outside its atlas: {mod_id}")
            key = urlsplit(atlas["FaceURL"]).path.rstrip("/").rsplit("/", 1)[-1]
            yield group, mod_id, engine_key, label, images[key.lower()], columns, rows, tile
    for engine_key, label in enumerate(ROLE_NAMES):
        if engine_key:
            yield "role_alias", 0, engine_key, label, "-", 0, 0, 0
    manifest = json.loads(Path(__file__).with_name("table-art.json").read_text(encoding="utf-8"))
    for hero in manifest["roles"]:
        yield "hero", hero["card"], hero["role"], hero["title"], hero["file"], 1, 1, 0
        if hero["role"] >= 201:
            yield "role_alias", 0, hero["role"], hero["title"], "-", 0, 0, 0
    yield "role_alias", 0, 108, "魔法少女（SP）", "-", 0, 0, 0
    for obj in manifest['anniversarySpecials']:
        yield "special", obj["card"], 0, obj["title"], obj["file"], 1, 1, 0


def run():
    parser = argparse.ArgumentParser()
    parser.add_argument("mods", type=Path, help="Existing Tabletop Simulator Mods directory")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    rows = list(make_rows(args.mods))
    counts = Counter(row[0] for row in rows)
    assert counts == {"basic": 150, "hero": 72, "special": 24, "expansion": 12, "role_alias": 72}
    heroes = [row[2] for row in rows if row[0] == "hero"]
    assert sorted(heroes) == [*range(1, 38), 108, *range(201,235)]
    card_ids = [row[1] for row in rows if row[0] != "role_alias"]
    assert len(set(card_ids)) == len(card_ids)
    args.output.write_text(
        "kind\tmod_id\tengine_key\tlabel\tcache_filename\tcolumns\trows\ttile\n"
        + "".join("\t".join(map(str, row)) + "\n" for row in rows),
        encoding="utf-8",
    )
    print(dict(counts))


if __name__ == "__main__":
    run()
