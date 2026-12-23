# DSi Open Camera - BlocksDS build file
#
# Voraussetzungen:
#   - BlocksDS SDK installiert (https://blocksds.skylyrac.net)
#   - Umgebungsvariable BLOCKSDS zeigt auf <blocksds>/core
#     (z.B. export BLOCKSDS=/opt/blocksds/core)

BLOCKSDS	?= /opt/blocksds/core

# User config

NAME		:= dsi-open-camera
GAME_TITLE	:= DSi Open Camera
GAME_SUBTITLE	:= Open-Source Kamera
GAME_AUTHOR	:= marv-in1

SOURCEDIRS	:= source
INCLUDEDIRS	:= source

# fat (SD-Karte) sitzt in libnds9, keine Extra-Lib noetig
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile

