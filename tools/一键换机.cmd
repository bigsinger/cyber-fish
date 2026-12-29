@echo off
setlocal EnableExtensions DisableDelayedExpansion
"%~dp0flash\launch.cmd" transfer %*
