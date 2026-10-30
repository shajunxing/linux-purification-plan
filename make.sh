#!/bin/sh
# 注意文件换行格式，CRLF要改成LF，否则 bash: ./make.sh: cannot execute: required file not found
musl-gcc -static -o bin/init src/init.c
