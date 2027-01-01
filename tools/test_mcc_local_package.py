"""Local MCC layouts use the native resolver, metadata and PNG readers."""
from pathlib import Path
import json
import shutil
import subprocess
import sys
import pytest
from harness import function
from mcc_test_support import chunk, png

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "port/linux/src"


@pytest.fixture(scope="module")
def local_tool(tmp_path_factory):
    cc = shutil.which("clang")
    if not cc:
        pytest.skip("clang required")
    work = tmp_path_factory.mktemp("local-mcc")
    driver = r'''
#include "posix.h"
#include "steam_workshop.h"
#include "mcc_local_package.h"
#include "mcc_manifest.h"
#include "mcc_menu_metadata.h"
#include "mcc_preview_image.h"
#include "png_decode.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int BOOL;
#define TRUE 1
#define FALSE 0
static const char *data_root, *steam = "", *disabled = "", *library = "";
static const char *platform_data_root(void) {return data_root;}
static const char *platform_save_root(void) {return data_root;}
static int recomplauncher_managed(void) {return getenv("TEST_MANAGED") != NULL;}
static const char *platform_custom_edition_root(void) {return "";}
static void make_directories(const char *p) {(void)p;}
int config_boolean(const char *p) {
    if(!strcmp(p,"game.workshop_maps"))return *steam != 0;
    return strcmp(p,disabled) && (!strcmp(p,"game.custom_edition") || !strcmp(p,"game.custom_edition_discovery"));
}
const char *config_string(const char *p) {
    if(!strcmp(p,"paths.logs"))return "./logs";
    if(!strcmp(p,"paths.mcc_maps"))return library;
    if(!strcmp(p,"paths.steam"))return steam;
    return !strcmp(p,disabled) ? "manual" : "";
}
#ifdef _WIN32
int steam_workshop_windows_roots(char paths[][STEAM_WORKSHOP_PATH_SIZE],int n) {(void)paths;(void)n;return 0;}
#endif
'''
    native = (SRC / "xbox_files.c").read_text()
    driver += "\n".join(function(native, name) for name in
                         ("trim_separators", "names_match", "translate_workshop", "log_file", "translate_elsewhere",
                          "platform_cache_root", "map_cache_file", "platform_translate_path"))
    sharing = (SRC.parent / "game/mcc_share.c").read_text()
    driver += r'''
typedef union { uint64_t QuadPart; } ULARGE_INTEGER;
static char volume[1024];
static int GetDiskFreeSpaceExA(const char *name, ULARGE_INTEGER *available, ULARGE_INTEGER *total, ULARGE_INTEGER *free_total) {
    platform_translate_path(name,volume,sizeof(volume));
    available->QuadPart=1;
    return 1;
}
'''
    driver += function((ROOT / "port/linux/game/map_share_files.c").read_text(), "map_share_file_allowed")
    driver += "\n".join(function(sharing, name) for name in ("mcc_share_io_publish", "mcc_share_free_bytes"))
    driver += r'''
int main(int argc,char **argv) {
    char path[1024],reason[128];struct mcc_preview_image image;
    static struct mcc_menu_metadata metadata;static struct mcc_manifest campaign;
    const struct steam_workshop_map_text *map;
    if(argc==6 && !strcmp(argv[1],"share")) {
        FILE *file=fopen(argv[2],"rb");
        const char *resource=argv[3][0] ? argv[3] : NULL;
        library=argv[5];
        if(!file)return 6;
#ifdef _WIN32
        printf("%d",map_share_file_allowed(_fileno(file),resource,atoi(argv[4])));
#else
        printf("%d",map_share_file_allowed(fileno(file),resource,atoi(argv[4])));
#endif
        fclose(file);
        return 0;
    }
    if(argc==5 && !strcmp(argv[1],"ce")) {
        FILE *file=NULL;
        steam=argv[2];
        disabled=argv[4];
        if(steam_workshop_custom_edition_resource(argv[3],NULL)) {
            if(!steam_workshop_custom_edition_resource(argv[3],&file))return 5;
            putchar(fgetc(file));
            fclose(file);
        }
        return 0;
    }
    if(argc>=5 && !strcmp(argv[1],"png")) {
        FILE *f=fopen(argv[2],"rb"); unsigned char *buf,*rgba; long len;
        unsigned long w=99,h=88,mf=strtoul(argv[3],NULL,10),md=strtoul(argv[4],NULL,10);
        unsigned long mb=argc>=6 ? strtoul(argv[5],NULL,10) : 0,i;
        if(!f || fseek(f,0,SEEK_END) || (len=ftell(f))<0 || fseek(f,0,SEEK_SET)){if(f)fclose(f);return 10;}
        buf=malloc(len ? (size_t)len : 1);
        if(!buf || (len && fread(buf,1,(size_t)len,f)!=(size_t)len)){free(buf);fclose(f);return 11;}
        fclose(f);
        rgba=png_decode_rgba(buf,(unsigned long)len,mf,md,mb,&w,&h);
        if(!rgba) { printf("FAIL %lu %lu\n",w,h); free(buf); return 0; }
        int ok=mcc_preview_png(buf,(unsigned)len,&image);
        printf("OK %lu %lu %d ",w,h,ok);
        for(i=0;i<w*h*4;i++) printf("%02x",rgba[i]);
        for(i=0;ok && i<w*h;i++) {
            uint32_t ex=((uint32_t)rgba[i*4+3]<<24)|((uint32_t)rgba[i*4]<<16)|((uint32_t)rgba[i*4+1]<<8)|rgba[i*4+2];
            if(image.pixels[i]!=ex) { printf(" MISMATCH"); break; }
        }
        if(ok) mcc_preview_image_free(&image);
        printf("\n"); free(rgba); free(buf); return 0;
    }
    if(argc==4 && !strcmp(argv[1],"folder")) {
        data_root=argv[2];
        if(mcc_preview_image_load("mcc_maps\\35530909\\arena",atoi(argv[3]),1,&image)) {
            printf("%u|%u\n",image.width,image.height);
            mcc_preview_image_free(&image);
        }
        return 0;
    }
    if(argc==3 && !strcmp(argv[1],"publish")) {
        data_root="."; library=argv[2];
        posix_mcc_share_set_maps(library);
        if(!mcc_share_free_bytes(NULL))return 7;
        puts(volume);
        printf("%d\n",mcc_share_io_publish("mcc_staging/dl_test","mcc_maps/dl_test"));
        return 0;
    }
    if(argc==5 && !strcmp(argv[1],"resolve")) {
        data_root="."; library=argv[2]; steam=argv[3];
        posix_mcc_share_set_maps(library);
        platform_translate_path(argv[4],path,sizeof(path));puts(path);
        return 0;
    }
    if(argc==4)library=argv[3];
    else if(argc!=3)return 2;
    data_root=argv[1];
    posix_mcc_share_set_maps(library);
    platform_translate_path(argv[2],path,sizeof(path));printf("%s\n",path);
    if(!mcc_manifest_package_root("mcc_maps\\35530909\\arena",path))return 3;
    if(mcc_menu_metadata_load(path,0,&metadata) && (map=mcc_menu_metadata_find(&metadata,"arena")))
        printf("%s|%s\n",metadata.title,map->title);
    if(mcc_preview_image_load("mcc_maps\\35530909\\arena",0,0,&image)) {
        printf("%u|%u\n",image.width,image.height);free(image.pixels);
    }
    if(mcc_manifest_for_level("mcc_maps\\35530909\\arena",&campaign,reason)==1)
        printf("%s|%s\n",campaign.title,campaign.missions[0].name);
    return 0;
}
'''
    (work / "driver.c").write_text(driver)
    windows = sys.platform == "win32"
    flags = ["--target=i686-pc-windows-msvc", "-fuse-ld=lld", "-D_CRT_SECURE_NO_WARNINGS"] if windows else ["-D_GNU_SOURCE"]
    files = ROOT / "port/windows/src/win32_files.c" if windows else SRC / "posix_files.c"
    zlib = ROOT / "port/third_party/zlib"
    sources = [work / "driver.c", files, *[SRC / (name + ".c") for name in
        ("steam_workshop", "mcc_local_package", "mcc_manifest", "mcc_menu_metadata", "mcc_preview_image",
         "png_decode", "posix_mcc_preview", "posix_mcc_share", "server_json")], *sorted(zlib.glob("*.c"))]
    exe = work / ("local.exe" if windows else "local")
    result = subprocess.run([cc, *flags, "-std=gnu11", "-DZ_PREFIX", "-I", str(SRC), "-I", str(zlib),
                             *map(str, sources), "-o", str(exe)], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr
    return exe


def test_managed_logs_and_map_cache_keep_the_rest_of_z(local_tool, tmp_path, monkeypatch):
    def resolve(name):
        return subprocess.check_output([local_tool, "resolve", "", "", name],
                                       cwd=tmp_path, text=True).strip()

    monkeypatch.delenv("TEST_MANAGED", raising=False)
    assert resolve(r"z:\cache000.map") == "./z/cache000.map"
    assert resolve(r"d:\debug.txt") == "./logs/debug.txt"
    assert resolve(r"d:\debug.old.txt") == "./debug.old.txt"
    assert resolve(r"d:\gamestate.txt") == "./gamestate.txt"
    monkeypatch.setenv("TEST_MANAGED", "1")
    for name in ("debug.txt", "Debug.OLD.txt", "gamestate.txt", "framedump.txt", "r-prof.txt"):
        assert resolve("d:/" + name) == "./logs/" + name
    assert resolve("d:/debug.old.txt.bak") == "./debug.old.txt.bak"
    assert resolve(r"z:\cache000.map") == "./cache/cache000.map"
    assert resolve("Z:/Cache123.MAP") == "./cache/Cache123.MAP"
    for name in ("saved/hdmu.map", "savegame.bin", "cache0.map", "cache000.map.bak", "cache1234.map",
                 "saved/player_profiles/cache001.map", "cacheABC.map"):
        assert resolve("z:/" + name) == "./z/" + name
    assert resolve("u:/cache000.map") == "./u/cache000.map"


def test_only_matching_ce_resources_can_be_shared_from_mcc(local_tool, tmp_path):
    def shareable(path, kind, fallback=False, separate=False):
        library = tmp_path / "External Library" if separate else ""
        return subprocess.check_output([local_tool, "share", path, kind, str(int(fallback)), library]) == b"1"

    installed = tmp_path / "Halo1/Maps/Custom_Edition/Loc.MAP"
    installed.parent.mkdir(parents=True)
    installed.write_bytes(b"MCC")
    for name in ("bitmaps", "sounds", "loc", "arena"):
        path = installed.with_name(name.capitalize() + ".MAP")
        path.write_bytes(b"MCC")
        assert shareable(path, name, True) == (name != "arena")
        assert not shareable(path, "")
    assert shareable(installed, "loc")
    assert not shareable(installed, "sounds", True)
    for folder in ("Halo1/Maps", "mcc_maps/_shared/multiplayer"):
        base = tmp_path / folder / "bitmaps.map"
        base.parent.mkdir(parents=True, exist_ok=True)
        base.write_bytes(b"base")
        assert not shareable(base, "bitmaps", True)
        assert not shareable(base, "bitmaps")
    for family in ("singleplayer", "multiplayer"):
        base = tmp_path / "External Library/_shared" / family / "bitmaps.map"
        base.parent.mkdir(parents=True)
        base.write_bytes(b"base")
        assert not shareable(base, "bitmaps", separate=True)
    loose = tmp_path / "custom_maps/loc.map"
    loose.parent.mkdir()
    loose.write_bytes(b"CE")
    assert shareable(loose, "loc")
    assert shareable(loose, "loc", separate=True)
    assert not shareable(loose, "loc", True)
    if sys.platform != "win32":
        link = loose.with_name("bitmaps.map")
        link.symlink_to(installed)
        assert not shareable(link, "bitmaps")
    linked = loose.with_name("sounds.map")
    linked.hardlink_to(installed)
    assert not shareable(linked, "sounds")


def test_custom_edition_resources(local_tool, tmp_path):
    second = tmp_path / "library"
    relative = Path("steamapps/common/Halo The Master Chief Collection/Halo1/Maps/Custom_Edition")
    first = tmp_path / relative
    other = second / relative
    first.mkdir(parents=True)
    other.mkdir(parents=True)
    (tmp_path / "steamapps/libraryfolders.vdf").write_text(f'"path" "{second.as_posix()}"')
    (first / "loc.map").write_bytes(b"A")
    (first / "sounds.map").write_bytes(b"A")
    (first / "bitmaps.map").mkdir()
    for name in ("Loc", "Bitmaps", "Sounds", "arena"):
        (other / f"{name}.MAP").write_bytes(b"B")

    def read(name, disabled=""):
        return subprocess.check_output([local_tool, "ce", tmp_path, name, disabled])

    for name in ("loc", "bitmaps", "sounds"):
        assert read(name) == b"B"
    for disabled in ("game.custom_edition", "game.custom_edition_discovery", "paths.custom_edition"):
        assert read("loc", disabled) == b""
    for name in ("arena", "../bitmaps", "loc.map", "sounds/sub", ""):
        assert read(name) == b""
    (first / "bitmaps.map").rmdir()
    (first / "bitmaps.map").write_bytes(b"A")
    assert read("loc") == b"A"


@pytest.mark.parametrize("nested", [False, True])
@pytest.mark.parametrize("root", ["absolute", ".", "external"])
def test_local_layout_metadata_resources_and_legacy_paths(local_tool, tmp_path, nested, root):
    library = tmp_path / "Shared Library" if root == "external" else tmp_path / "mcc_maps"
    package = library / "35530909"
    maps = package / "Maps" if nested else package
    maps.mkdir(parents=True)
    (maps / "arena.map").write_bytes(b"map identity")
    (package / "ModInfo.json").write_text(json.dumps({"Engine": "Halo1", "Title": {"Neutral": "My Mod"},
        "GameModContents": {"HasCampaign": True, "MultiplayerMaps": ["arena.json"]}}))
    (package / "arena.json").write_text(json.dumps({"MapFileName": "arena", "Title": {"Neutral": "My Arena"},
        "Images": {"Thumbnail": "thumb.png"}, "ScenarioFile": "levels/arena/arena", "CampaignMapKind": "Default"}))
    (package / "CampaignInfo.json").write_text(json.dumps({"Title": {"Neutral": "My Campaign"}, "CampaignMaps": ["arena.json"]}))
    (package / "thumb.png").write_bytes(png()[0])
    def run(request):
        data_root = "." if root == "." else str(tmp_path)
        result = subprocess.run([str(local_tool), data_root, request, str(library) if root == "external" else ""], cwd=tmp_path,
                                capture_output=True, text=True, check=True)
        paths = result.stdout.splitlines()
        return tmp_path / paths[0], paths[1:]
    path, metadata = run("mcc_maps/35530909/arena.map")
    assert path == maps / "arena.map"
    assert metadata == ["My Mod|My Arena", "3|2", "My Campaign|arena"]
    # A directly installed file wins over the nested copy, even if it is empty.
    (package / "arena.map").write_bytes(b"")
    assert run("mcc_maps/35530909/arena.map")[0] == package / "arena.map"
    resource = package / "halo1/maps"
    resource.mkdir(parents=True)
    (resource / "sounds.map").write_bytes(b"package sounds")
    assert run("mcc_maps/35530909/sounds.map")[0] == resource / "sounds.map"
    for family in ("maps", "custom_maps"):
        assert run(family + "/arena.map")[0] == tmp_path / family / "arena.map"
    assert (package / "ModInfo.json").exists() and (maps / "arena.map").exists()


def test_mcc_library_and_workshop_precedence(local_tool, tmp_path):
    library = tmp_path / "Shared Library"
    steam = tmp_path / "Steam"
    item = steam / "steamapps/workshop/content/976730/35530909"
    shared = steam / "steamapps/common/Halo The Master Chief Collection/halo1/maps/custom_edition"
    for folder in (library, tmp_path / "mcc_maps/35530909", item / "maps", item / "halo1/maps", shared):
        folder.mkdir(parents=True)
    (item / "ModInfo.json").write_text(json.dumps({"Engine": "Halo1", "GameModContents": {"MultiplayerMaps": ["arena.json"]}}))
    (item / "arena.json").write_text(json.dumps({"ScenarioFile": "levels/arena/arena"}))
    (item / "maps/arena.map").touch()
    (item / "halo1/maps/sounds.map").touch()
    (shared / "bitmaps.map").touch()
    (library / "Arena.MAP").touch()

    def resolve(request, root=str(library) + "/", source=steam):
        result = subprocess.check_output([local_tool, "resolve", root, source, request], cwd=tmp_path, text=True)
        return tmp_path / result.strip() if result.strip() else None

    assert resolve(r"d:\MCC_MAPS") == library
    assert resolve("mcc_maps/arena.map") == library / "Arena.MAP"
    assert resolve(r"D:\mcc_maps\arena.map", "Shared Library") == library / "Arena.MAP"
    assert resolve("mcc_maps/bitmaps.map") == library / "bitmaps.map"
    assert resolve("mcc_maps_extra/arena.map") == tmp_path / "mcc_maps_extra/arena.map"
    assert resolve("mcc_staging/dl_test", "") == tmp_path / "mcc_staging/dl_test"
    assert resolve("mcc_staging/dl_test") == library / ".mcc_staging/dl_test"
    assert resolve(r"d:\mcc_staging\dl_test\arena.map") == library / ".mcc_staging/dl_test/arena.map"
    assert resolve("mcc_maps/35530909/arena.map") == item / "maps/arena.map"
    assert resolve("mcc_maps/35530909/sounds.map") == item / "halo1/maps/sounds.map"
    assert resolve("mcc_maps/35530909/arena.map", source="") == library / "35530909/arena.map"
    assert resolve("mcc_maps/35530909/arena.map", "") == tmp_path / "mcc_maps/35530909/arena.map"
    assert resolve("mcc_maps/_shared/multiplayer/bitmaps.map") == shared / "bitmaps.map"
    (library / "35530909").mkdir()
    (library / "_shared/MultiPlayer").mkdir(parents=True)
    (library / "_shared/MultiPlayer/BITMAPS.map").touch()
    assert resolve("mcc_maps/35530909/arena.map") == library / "35530909/arena.map"
    assert resolve("mcc_maps/35530909/sounds.map") == library / "35530909/sounds.map"
    assert resolve("mcc_maps/_shared/multiplayer/bitmaps.map") == library / "_shared/MultiPlayer/BITMAPS.map"
    assert resolve(r"D:\mcc_maps\_shared\multiplayer\bitmaps.map") == library / "_shared/MultiPlayer/BITMAPS.map"
    assert resolve("mcc_maps/arena.map", "x" * 1024) is None


@pytest.mark.parametrize("external", [True, False])
def test_mcc_download_volume_and_publication(local_tool, tmp_path, external):
    library = tmp_path / ("Game Library" if external else "mcc_maps")
    staging = library / ".mcc_staging" if external else tmp_path / "mcc_staging"
    package = staging / "dl_test"
    library.mkdir()
    package.mkdir(parents=True)
    (package / "arena.map").write_bytes(b"download")

    def publish():
        out = subprocess.check_output([local_tool, "publish", library if external else ""], cwd=tmp_path, text=True)
        volume, published = out.splitlines()
        assert tmp_path / volume == (library if external else tmp_path)
        return published == "1"

    assert publish()
    assert not package.exists()
    package.mkdir()
    (package / "arena.map").write_bytes(b"second")
    assert not publish()
    assert (library / "dl_test/arena.map").read_bytes() == b"download"
    assert (package / "arena.map").read_bytes() == b"second"
    if external:
        assert not (tmp_path / "mcc_staging").exists()
        assert not (tmp_path / "mcc_maps").exists()


@pytest.mark.parametrize("campaign", [False, True])
def test_folder_preview_uses_declared_assets_only(local_tool, tmp_path, campaign):
    package = tmp_path / "mcc_maps/35530909"
    assets = package / "assets/Thumbnails"
    assets.mkdir(parents=True)
    (package / "arena.map").write_bytes(b"map identity")
    (package / "ModInfo.json").write_text(json.dumps({"Engine": "Halo1",
        "GameModContents": {"HasCampaign": True, "MultiplayerMaps": ["mp.json", "arena.json"]}}))
    (package / "CampaignInfo.json").write_text(json.dumps({"CampaignMaps": ["mission.json", "arena.json"]}))
    # The browser may sort arena first, but the package author lists zone first.
    (package / "zone.map").write_bytes(b"map identity")
    (package / "arena.json").write_text(json.dumps({"ScenarioFile": "levels/arena/arena",
        "Images": {"Large": "assets/Thumbnails/other.png"}}))
    (assets / "other.png").write_bytes(png(width=9)[0])
    (package / "map.png").write_bytes(png(width=5)[0])
    (assets / "large.png").write_bytes(png(width=7)[0])
    (assets / "small.png").write_bytes(png()[0])

    def preview(large, thumbnail):
        (package / ("mission.json" if campaign else "mp.json")).write_text(json.dumps({
            "ScenarioFile": "levels/zone/zone", "Images": {"Large": large, "Thumbnail": thumbnail}}))
        return subprocess.check_output([local_tool, "folder", tmp_path, str(int(campaign))], text=True).strip()

    small = "assets/Thumbnails/small.png"
    large = r"ASSETS\Thumbnails\large.png"
    assert preview(large, small) == "7|2"
    assert preview("map.png", small) == "3|2"
    assert preview("map.png", "map.png") == ""
    (assets / "large.png").write_bytes(b"bad image")
    assert preview(large, small) == "3|2"
    (assets / "small.png").unlink()
    assert preview(large, small) == ""


@pytest.mark.parametrize("size", [(1, 1), (7, 5)])
@pytest.mark.parametrize("channels", [3, 4])
@pytest.mark.parametrize("filter_type", [0, 1, 2, 3, 4])
def test_shared_png_decoder_all_filters_and_channels(local_tool, tmp_path, size, channels, filter_type):
    w, h = size
    extra = chunk(b"PLTE", b"\x01\x02\x03") + chunk(b"tEXt", b"Comment\x00ok")
    raw_png, raw_pixels = png(width=w, height=h, channels=channels, filter_type=filter_type, extra=extra)
    target = tmp_path / f"f{filter_type}_c{channels}_{w}x{h}.png"
    target.write_bytes(raw_png)
    out = subprocess.run([str(local_tool), "png", str(target), "0", "2048"], capture_output=True, text=True, check=True).stdout.strip()
    expected = raw_pixels if channels == 4 else b"".join(raw_pixels[i:i + 3] + b"\xff" for i in range(0, len(raw_pixels), 3))
    assert out == f"OK {w} {h} 1 {expected.hex()}"


@pytest.mark.parametrize("filter_type", range(5))
def test_indexed_workshop_png(local_tool, tmp_path, filter_type):
    palette = bytes(range(256)) * 3
    alpha = bytes(range(128))
    extra = chunk(b"PLTE", palette) + chunk(b"tRNS", alpha)
    data, indices = png(width=16, height=16, channels=1, filter_type=filter_type, extra=extra)
    expected = b"".join(palette[i*3:i*3+3] + bytes([alpha[i] if i < len(alpha) else 255]) for i in indices)
    target = tmp_path / "indexed.png"
    target.write_bytes(data)
    assert subprocess.check_output([local_tool, "png", target, "0", "2048"], text=True).strip() == \
        f"OK 16 16 1 {expected.hex()}"


def test_indexed_workshop_png_bounds(local_tool, tmp_path):
    palette = chunk(b"PLTE", b"\x01\x02\x03")
    alpha = chunk(b"tRNS", b"\x50")
    target = tmp_path / "indexed.png"

    def decode(extra, index=0):
        target.write_bytes(png(width=1, height=1, channels=1, extra=extra, raw=bytes([0, index]))[0])
        return subprocess.check_output([local_tool, "png", target, "0", "2048"], text=True).strip()

    assert decode(palette) == "OK 1 1 1 010203ff"
    assert decode(palette + alpha) == "OK 1 1 1 01020350"
    assert decode(palette, 1) == "FAIL 99 88"
    for extra in (b"", palette * 2, alpha + palette, palette + alpha * 2, chunk(b"PLTE", bytes(771)),
                  chunk(b"PLTE", bytes(2)), palette + chunk(b"tRNS", bytes(2))):
        assert decode(extra) == "FAIL 99 88"


def test_shared_png_decoder_idat_splits_and_rejections(local_tool, tmp_path):
    valid, raw_pixels = png(width=4, height=3, channels=4, filter_type=4)
    ihdr_end = 8 + 25
    idat_len = int.from_bytes(valid[ihdr_end:ihdr_end + 4], "big")
    idat_body = valid[ihdr_end + 8:ihdr_end + 8 + idat_len]
    iend = valid[ihdr_end + 12 + idat_len:]
    split_idat = valid[:ihdr_end] + chunk(b"IDAT", idat_body[:4]) + chunk(b"IDAT", idat_body[4:]) + iend
    noncontig = valid[:ihdr_end] + chunk(b"IDAT", idat_body[:4]) + chunk(b"tEXt", b"a\x00b") + chunk(b"IDAT", idat_body[4:]) + iend
    split_file = tmp_path / "split.png"; split_file.write_bytes(split_idat)
    assert subprocess.run([str(local_tool), "png", str(split_file), "0", "2048"],
                          capture_output=True, text=True, check=True).stdout.strip() == f"OK 4 3 1 {raw_pixels.hex()}"
    bad_crc = bytearray(valid); bad_crc[-1] ^= 0xff
    bad_cases = [
        ("bad_crc", bytes(bad_crc), "0", "2048", "0"), ("trailing", valid + b"\x00", "0", "2048", "0"),
        ("noncontig", noncontig, "0", "2048", "0"), ("trns", png(extra=chunk(b"tRNS", b"\x00" * 6))[0], "0", "2048", "0"),
        ("critical", png(extra=chunk(b"TEST", b"x"))[0], "0", "2048", "0"),
        ("reserved", png(extra=chunk(b"test", b"x"))[0], "0", "2048", "0"),
        ("max_file", valid, str(len(valid) - 1), "2048", "0"),
        ("max_dim", valid, "0", "3", "0"), ("max_dec", valid, "0", "2048", "64"),
    ]
    for name, payload, mf, md, mb in bad_cases:
        target = tmp_path / f"{name}.png"; target.write_bytes(payload)
        out = subprocess.run([str(local_tool), "png", str(target), mf, md, mb],
                             capture_output=True, text=True, check=True).stdout.strip()
        assert out == "FAIL 99 88", (name, out)
