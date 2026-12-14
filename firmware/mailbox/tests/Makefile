# SPDX-FileCopyrightText: 2026 usimd
# SPDX-License-Identifier: Apache-2.0

SHELL := /bin/bash

test: packet_test
	./packet_test | diff - <(python3 ../tools/provision.py vector) && echo "C matches Python reference"

packet_test: packet_test.c ../packet.c ../xtea.c ../../common/strip_frame.c
	cc -std=c99 -Wall -Wextra -Werror -I.. -I../../common -o $@ $^

clean:
	rm -f packet_test
