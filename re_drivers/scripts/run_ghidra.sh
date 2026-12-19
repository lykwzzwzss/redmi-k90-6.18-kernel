#!/bin/bash
# run_ghidra.sh <project_name> <ko_path> <output_c_path>
set -e
BASE=/home/kokomi/projects/k90kernel/re_drivers
GH=$BASE/tools/ghidra_12.2_PUBLIC
export JAVA_HOME=$BASE/tools/jdk25
export PATH=$JAVA_HOME/bin:$PATH
export TMPDIR=$BASE/tools/tmp
export GHIDRA_HEADLESS_MAXMEM=${GHIDRA_HEADLESS_MAXMEM:-2G}
export GHIDRA_HEADLESS_JAVA_OPTIONS="-Duser.home=$BASE/tools/ghidra_home -Djava.io.tmpdir=$BASE/tools/tmp -Dapplication.settingsdir=$BASE/tools/ghidra_settings -Dapplication.cachedir=$BASE/tools/ghidra_cache"
PROJ="$1"; KO="$2"; OUT="$3"
mkdir -p "$BASE/tools/ghidra_projects" "$BASE/tools/ghidra_home" "$BASE/tools/ghidra_settings" "$BASE/tools/ghidra_cache" "$BASE/tools/tmp" "$(dirname "$OUT")"
$GH/support/analyzeHeadless "$BASE/tools/ghidra_projects" "$PROJ" -import "$KO" -overwrite -analysisTimeoutPerFile 600 -scriptPath "$BASE/tools/ghidra_scripts" -postScript ExportDecomp.java "$OUT" -deleteProject
