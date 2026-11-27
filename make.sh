#!/bin/sh
# 注意文件换行格式，CRLF要改成LF，否则 bash: ./make.sh: cannot execute: required file not found
# set -e 会在命令失败时终止脚本，并返回失败命令的退出状态码
set -e
# 可以不用 -static 了
# musl没有继承gcc的 LIBRARY_PATH
cd "$(dirname "$(realpath "$0")")"
musl-gcc -Wall -fPIE -O3 -pie -s -o bin/init src/init.c /projects/sjx-script/bin/js.so
cp /projects/sjx-script/bin/js.so bin/
cp /projects/sjx-script/bin/js bin/
cp /projects/sjx-script/bin/jsrepl bin/
