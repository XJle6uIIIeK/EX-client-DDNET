# 请抬头享受阳光｜日子很好 我很我---------致咩子
#!/usr/bin/env python3
"""
ExClient 头文件保护宏检查工具

基于上游 scripts/check_header_guards.py 适配，支持 ExClient 的混合命名约定：
  - 上游 DDNet 文件：按路径生成（如 ENGINE_CLIENT_FOO_H）
  - TaterClient 继承文件：使用 TCLIENT 前缀（如 GAME_CLIENT_COMPONENTS_TCLIENT_*_H）
  - ExClient 自研文件：使用 EXCLIENT 前缀（如 GAME_CLIENT_COMPONENTS_EXCLIENT_*_H）
  - ExUi 框架文件：使用 EX_UI 前缀（如 GAME_CLIENT_EX_UI_*_H）
  - RiClient 继承文件：使用 RCLIENT 前缀（如 GAME_CLIENT_COMPONENTS_RCLIENT_*_H）

用法：
  python exclient_scripts/check_header_guards.py           # 检查所有头文件
  python exclient_scripts/check_header_guards.py --ex-only # 仅检查 ExClient 特有目录
  python exclient_scripts/check_header_guards.py --fix     # 输出修复建议
"""

import os
import sys

os.chdir(os.path.dirname(__file__) + "/..")

PATH = "src/"

EXCEPTIONS = [
    "src/base/unicode/confusables.h",
    "src/base/unicode/confusables_data.h",
    "src/base/unicode/tolower.h",
    "src/base/unicode/tolower_data.h",
    "src/tools/config_common.h",
]

GUARD_OVERRIDES = {
    "src/ex/update/updater_arguments.h": "EX_UPDATE_UPDATER_ARGUMENTS_H",
    "src/ex/hooks/netease/ex_netease_bootstrap.h": "EX_HOOKS_NETEASE_EX_NETEASE_BOOTSTRAP_H",
    "src/ex/hooks/netease/ex_netease_cdp.h": "EX_HOOKS_NETEASE_EX_NETEASE_CDP_H",
    "src/ex/hooks/netease/ex_netease_cdp_client.h": "EX_HOOKS_NETEASE_EX_NETEASE_CDP_CLIENT_H",
    "src/ex/hooks/netease/ex_netease_frontend_bridge.h": "EX_HOOKS_NETEASE_EX_NETEASE_FRONTEND_BRIDGE_H",
    "src/ex/hooks/soda/ex_soda_probe.h": "EX_HOOKS_SODA_EX_SODA_PROBE_H",
    "src/ex/hooks/soda/ex_soda_protocol.h": "EX_HOOKS_SODA_EX_SODA_PROTOCOL_H",
    "src/ex/hooks/soda/ex_soda_watchdog.h": "EX_HOOKS_SODA_EX_SODA_WATCHDOG_H",
    "src/ex/hooks/soda/ex_soda_writer.h": "EX_HOOKS_SODA_EX_SODA_WRITER_H",
    "src/ex/music/ex_kugou_protocol.h": "EX_MUSIC_EX_KUGOU_PROTOCOL_H",
    "src/ex/music/ex_music_source.h": "EX_MUSIC_EX_MUSIC_SOURCE_H",
    "src/ex/music/ex_qqmusic_protocol.h": "EX_MUSIC_EX_QQMUSIC_PROTOCOL_H",
    "src/ex/music/ex_kugou_source.h": "EX_MUSIC_EX_KUGOU_SOURCE_H",
    "src/ex/music/ex_qqmusic_source.h": "EX_MUSIC_EX_QQMUSIC_SOURCE_H",
    "src/ex/music/ex_music_publication.h": "EX_MUSIC_EX_MUSIC_PUBLICATION_H",
}

EXCLIENT_DIRS = [
    "src/game/client/components/exclient/",
    "src/game/client/components/tclient/",
    "src/game/client/ExUi/",
]


def path_to_guard(filename):
    return "_".join(filename.split(PATH)[1].split("/"))[:-2].upper() + "_H"


def get_expected_guard(filename):
    if filename in GUARD_OVERRIDES:
        return "#ifndef " + GUARD_OVERRIDES[filename]
    return "#ifndef " + path_to_guard(filename)


def is_exclient_file(filename):
    return any(filename.startswith(d) for d in EXCLIENT_DIRS)


def check_file(filename, show_fix=False):
    if filename in EXCEPTIONS:
        return False
    error = False
    with open(filename, encoding="utf-8") as file:
        for line in file:
            if line == "// This file can be included several times.\n":
                break
            stripped = line.lstrip()
            if (
                line.startswith("\t")
                or line.startswith(" ")
                or stripped.startswith("/")
                or stripped.startswith("*")
                or stripped == ""
                or stripped == "\r\n"
                or stripped == "\n"
            ):
                continue
            expected_guard = get_expected_guard(filename)
            path_guard = "#ifndef " + path_to_guard(filename)
            if line.startswith("#ifndef"):
                if line[:-1] != expected_guard:
                    error = True
                    source = (
                        "EXClient override"
                        if filename in GUARD_OVERRIDES
                        else "path-based"
                    )
                    print(f"Wrong header guard in {filename}")
                    print(f"  is:      {line[:-1]}")
                    print(f"  expect:  {expected_guard} ({source})")
                    if line[:-1] != path_guard and filename not in GUARD_OVERRIDES:
                        print(f"  path:    {path_guard}")
                    if show_fix:
                        print(
                            f"  fix:     sed -i 's/{line[:-1].replace('#ifndef ', '')}/{expected_guard.replace('#ifndef ', '')}/' {filename}"
                        )
            else:
                error = True
                print(
                    f"Missing header guard in {filename}, should be: {expected_guard}"
                )
            break
    return error


def check_dir(directory, ex_only=False, show_fix=False):
    errors = 0
    file_list = os.listdir(directory)
    for file in file_list:
        path = directory + file
        if os.path.isdir(path):
            if file not in ("external", "generated", "rust-bridge"):
                errors += check_dir(path + "/", ex_only, show_fix)
        elif file.endswith(".h") and file != "keynames.h":
            if ex_only and not is_exclient_file(path):
                continue
            errors += check_file(path, show_fix)
    return errors


def main():
    import argparse

    parser = argparse.ArgumentParser(description="Check ExClient header guards")
    parser.add_argument(
        "--ex-only",
        action="store_true",
        help="Only check ExClient-specific directories",
    )
    parser.add_argument("--fix", action="store_true", help="Show fix suggestions")
    args = parser.parse_args()

    errors = check_dir(PATH, ex_only=args.ex_only, show_fix=args.fix)
    if errors:
        print(f"\nFound {errors} header guard issue(s).")
    else:
        print("All header guards are correct.")
    return int(errors != 0)


if __name__ == "__main__":
    sys.exit(main())
