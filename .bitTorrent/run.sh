#!/bin/sh

set -e 

exec $(dirname "$0")/build/bittorrent "$@"