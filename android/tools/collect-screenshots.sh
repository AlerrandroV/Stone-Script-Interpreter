#!/bin/sh
# Brings what the UI tests saved in the app's files/screenshots to
# FOLDER/screenshots. Through the app itself (run-as), because since Android
# 11 not even adb reads an app's folder on the shared storage.
# Usage: collect-screenshots.sh folder
set -eu
adb exec-out run-as io.github.alerrandrov.mindstone.debug tar -cf - -C files screenshots | tar -xf - -C "$1"
ls "$1/screenshots" | wc -l
