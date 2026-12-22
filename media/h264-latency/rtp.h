/* SPDX-License-Identifier: MIT */
#include <libavcodec/packet.h>
#include <libavformat/avio.h>

int rtp_open(AVIOInterruptCB, int);
int rtp_frame(AVPacket *);
void rtp_request(void);
int rtp_close(void);
