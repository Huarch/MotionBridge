"""Build a single-file portable distribution from an existing Release build.

Qt stays dynamically linked inside a replaceable local runtime cache. The
launcher embeds a Windows CAB, so extraction needs no external archiver.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile


def run(command: list[str], **kwargs) -> str:
    result = subprocess.run([str(item) for item in command], check=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", **kwargs)
    return result.stdout


def build_package(build: Path, qt: Path, compiler_bin: Path, output: Path) -> dict:
    repo = Path(__file__).resolve().parents[1]
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    if "CMAKE_BUILD_TYPE:STRING=Release" not in cache:
        raise RuntimeError("Portable packages require a Release build (CMAKE_BUILD_TYPE=Release).")
    version = re.search(r"project\(MotionBridge VERSION ([\d.]+)", (repo / "CMakeLists.txt").read_text()).group(1)
    identity = version + "-portable-" + datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    work_root = repo / "out"
    work_root.mkdir(exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix="portable-package-", dir=work_root))
    runtime = work / "runtime"
    runtime.mkdir()
    env = os.environ.copy()
    env["PATH"] = str(compiler_bin) + os.pathsep + str(qt / "bin") + os.pathsep + env["PATH"]
    executable = runtime / "MotionBridge.App.exe"
    shutil.copy2(build / "MotionBridge.exe", executable)
    run([compiler_bin / "strip.exe", "--strip-unneeded", executable], env=env)
    offline_replay = build / "motion_capture_replay.exe"
    if offline_replay.is_file():
        replay_target = runtime / offline_replay.name
        shutil.copy2(offline_replay, replay_target)
        run([compiler_bin / "strip.exe", "--strip-unneeded", replay_target], env=env)
    deploy_log = run([qt / "bin/windeployqt.exe", "--release", "--no-quick-import", "--no-translations",
                      "--no-system-d3d-compiler", "--skip-plugin-types", "qmltooling,generic",
                      "--dir", runtime, "--plugindir", runtime / "plugins", executable], env=env)
    (work / "deploy.log").write_text(deploy_log, encoding="utf-8")

    # Resolve mandatory imports and the imports used by each module's embedded
    # QML. Optional style imports are excluded; Fluent requires Fusion and Basic.
    pending = {"QtQuick", "QtQuick.Window", "QtQuick.Controls", "QtQuick.Controls.FluentWinUI3",
               "QtQuick.Layouts", "QtQuick.Effects", "QtQuick3D"}
    modules: dict[str, Path] = {}
    while pending:
        name = pending.pop()
        if name in modules:
            continue
        source = qt / "qml" / name.replace(".", "/")
        descriptor = source / "qmldir"
        if not descriptor.is_file():
            raise RuntimeError(f"Missing Qt module: {name}")
        modules[name] = source
        directory = descriptor.read_text(encoding="utf-8")
        imports = re.findall(r"^(?:import|depends)\s+([A-Z][A-Za-z0-9_.]*)", directory, re.M)
        for qml in source.glob("*.qml"):
            imports += re.findall(r"^\s*import\s+([A-Z][A-Za-z0-9_.]*)", qml.read_text(encoding="utf-8"), re.M)
        pending.update(item for item in imports if item not in modules)
        target = runtime / "qml" / name.replace(".", "/")
        target.mkdir(parents=True, exist_ok=True)
        shutil.copy2(descriptor, target / "qmldir")
        for plugin in source.glob("*.dll"):
            if not plugin.stem.endswith("d") or not plugin.with_name(plugin.stem[:-1] + ".dll").is_file():
                shutil.copy2(plugin, target / plugin.name)
        # Official Qt modules with a qrc preference carry QML/assets inside
        # their DLLs. Keep source assets for any filesystem-only module.
        if not re.search(r"^prefer\s+:/", directory, re.M):
            for item in source.iterdir():
                if item.is_file() and item.suffix in {".qml", ".js", ".png", ".svg"}:
                    shutil.copy2(item, target / item.name)

    # Follow PE imports for the selected plugins, rather than copying every Qt
    # control-style DLL. System libraries are supplied by Windows itself.
    binary_index = {p.name.lower(): p for p in (qt / "bin").glob("*.dll")}
    binary_index.update({p.name.lower(): p for p in compiler_bin.glob("*.dll")})
    system_root = Path(os.environ.get("SystemRoot", "C:/Windows"))
    queue = list(runtime.rglob("*.dll")) + [executable]
    scanned: set[Path] = set()
    unresolved: set[str] = set()
    while queue:
        binary = queue.pop()
        if binary in scanned:
            continue
        scanned.add(binary)
        imports = re.findall(r"DLL Name:\s+(\S+)", run([compiler_bin / "objdump.exe", "-p", binary], env=env))
        for dependency in imports:
            dest = runtime / dependency
            if dest.is_file():
                if dest not in scanned:
                    queue.append(dest)
            elif dependency.lower() in binary_index:
                shutil.copy2(binary_index[dependency.lower()], dest)
                queue.append(dest)
            elif not dependency.lower().startswith(("api-ms-", "ext-ms-")) and not (system_root / "System32" / dependency).is_file():
                unresolved.add(dependency)
    if unresolved:
        raise RuntimeError("Unresolved native dependencies: " + ", ".join(sorted(unresolved)))
    (runtime / "qt.conf").write_text("[Paths]\nPrefix=.\nPlugins=plugins\nQmlImports=qml\n", encoding="ascii")
    shutil.copy2(repo / "portable.mode", runtime / "portable.mode")
    docs = runtime / "docs"
    docs.mkdir()
    for relative in ("README.md", "README-ZH.md", "THIRD_PARTY_NOTICES.md"):
        shutil.copy2(repo / relative, docs / relative)
    shutil.copy2(repo / "docs/DEVELOPMENT_CAPTURE.md", docs / "DEVELOPMENT_CAPTURE.md")
    shutil.copy2(repo / "assets/models/sr6/LICENSE-osr-emu.txt", docs / "LICENSE-osr-emu.txt")
    shutil.copy2(repo / "assets/icons/fluent/LICENSE.txt", docs / "LICENSE-fluent-system-icons.txt")
    for license_file in sorted((repo / "assets/licenses").glob("*")):
        if license_file.is_file():
            shutil.copy2(license_file, docs / license_file.name)
    manifest = {"version": version, "packageId": identity, "configuration": "Release", "layout": "single-file-portable",
                "modules": sorted(modules), "configurationPath": "config/motion-bridge.ini", "runtimePath": "cache/runtime"}
    (runtime / "build-info.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    files = sorted(p for p in runtime.rglob("*") if p.is_file())
    directives = [".OPTION EXPLICIT", ".Set Cabinet=on", ".Set Compress=on", ".Set CompressionType=LZX",
                  ".Set CompressionMemory=21", ".Set CabinetNameTemplate=runtime.cab", ".Set DiskDirectoryTemplate=.",
                  ".Set MaxDiskSize=0", ".Set MaxCabinetSize=0", ".Set FolderSizeThreshold=2147483647",
                  ".Set InfFileName=runtime.inf", ".Set RptFileName=runtime.rpt"]
    for item in files:
        relative = item.relative_to(runtime)
        directives.extend([f'.Set DestinationDir="{relative.parent if relative.parent != Path(".") else ""}"', f'"{item}" "{item.name}"'])
    (work / "runtime.ddf").write_text("\n".join(directives) + "\n", encoding="utf-8")
    (work / "cabinet.log").write_text(run(["makecab.exe", "/F", "runtime.ddf"], cwd=work, env=env), encoding="utf-8")
    if (work / "runtime.cab").stat().st_size >= 2**31:
        raise RuntimeError("Runtime cabinet exceeds the launcher's supported size.")
    icon_resource = (repo / "assets/icons/motion-bridge.rc").read_text(encoding="utf-8")
    for key, value in zip(("MAJOR", "MINOR", "PATCH"), version.split(".")):
        icon_resource = icon_resource.replace(f"@PROJECT_VERSION_{key}@", value)
    icon_resource = icon_resource.replace("@PROJECT_VERSION@", version)
    (work / "portable.rc").write_text(icon_resource + '\n101 RCDATA "runtime.cab"\n', encoding="utf-8")
    shutil.copy2(repo / "assets/icons/motion-bridge.ico", work / "motion-bridge.ico")
    run([compiler_bin / "windres.exe", "-i", "portable.rc", "-o", "portable-icon.o", "-O", "coff"], cwd=work, env=env)
    output.mkdir(parents=True, exist_ok=True)
    staged_exe = work / "MotionBridge.exe"
    run([compiler_bin / "g++.exe", "-std=c++20", "-Os", "-s", "-static", "-municode", "-mwindows",
         '-DMOTION_BRIDGE_PACKAGE_ID=L"' + identity + '"', repo / "src/launcher/main.cpp", work / "portable-icon.o",
         "-lcabinet", "-o", staged_exe], cwd=work, env=env)
    # Only replace the entry point. Existing extracted-copy settings are never
    # inputs to the distributable and are never removed by the package builder.
    pending_exe = output / "MotionBridge.exe.new"
    shutil.copy2(staged_exe, pending_exe)
    pending_exe.replace(output / "MotionBridge.exe")
    zip_path = output.parent / "MotionBridge-portable.zip"
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_STORED) as package:
        package.write(output / "MotionBridge.exe", "MotionBridge.exe")
    report = {**manifest, "work": str(work), "directory": str(output), "archive": str(zip_path),
              "runtimeFiles": len(files), "runtimeBytes": sum(p.stat().st_size for p in files),
              "exeBytes": (output / "MotionBridge.exe").stat().st_size, "archiveBytes": zip_path.stat().st_size}
    (work / "package-report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    (repo / "out/portable-package-current.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--qt", type=Path, required=True)
    parser.add_argument("--compiler-bin", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "dist/MotionBridge-portable")
    args = parser.parse_args()
    print(json.dumps(build_package(args.build.resolve(), args.qt.resolve(), args.compiler_bin.resolve(), args.output.resolve()), indent=2))
