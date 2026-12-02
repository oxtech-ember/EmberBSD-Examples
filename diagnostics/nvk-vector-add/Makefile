# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026 EmberBSD contributors.

PKG_CONFIG?=	pkg-config
GLSLANG?=	glslangValidator
VULKAN_CFLAGS?=	$$(${PKG_CONFIG} --cflags vulkan)
VULKAN_LIBS?=	$$(${PKG_CONFIG} --libs vulkan)

all: nvk-vector-add vector-add.spv

nvk-vector-add: nvk-vector-add.c
	${CC} ${CPPFLAGS} ${CFLAGS} -std=c11 -Wall -Wextra -Wpedantic \
	    ${VULKAN_CFLAGS} ${LDFLAGS} -o $@ nvk-vector-add.c ${VULKAN_LIBS}

vector-add.spv: vector-add.comp
	${GLSLANG} -V --target-env vulkan1.2 -o $@ vector-add.comp
