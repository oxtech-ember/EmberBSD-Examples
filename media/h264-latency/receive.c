/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 EmberBSD contributors (AI-assisted).
 * Adapted from media/h265-rtp/ffmpeg-h265-receive.c.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>

#include "display.h"
#include "rtp.h"

struct deadline {
	int64_t start, last;
	int expired;
};

int64_t
now_us(void)
{
	struct timespec ts;

	if (clock_gettime(CLOCK_MONOTONIC, &ts) < 0) {
		perror("clock_gettime");
		exit(1);
	}
	return (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

static int
stop(void *arg)
{
	struct deadline *d = arg;
	int64_t now = now_us();

	if (now - d->start >= 300000000)
		d->expired = 2;
	else if (d->last && now - d->last >= 1500000)
		d->expired = 1;
	else if (!d->last && now - d->start >= 10000000)
		d->expired = 2;
	return d->expired;
}

static int
decode(AVCodecContext *ctx, AVPacket *pkt, AVFrame *frame, unsigned *count)
{
	int rc = avcodec_send_packet(ctx, pkt);

	if (rc < 0)
		return rc;
	while ((rc = avcodec_receive_frame(ctx, frame)) == 0) {
		int64_t ready = now_us();
		int corrupt = !!((frame->flags & AV_FRAME_FLAG_CORRUPT) ||
		    frame->decode_error_flags);

		if (*count == 0)
			fprintf(stderr, "video %dx%d threads %d type %d\n",
			    frame->width, frame->height, ctx->thread_count,
			    ctx->active_thread_type);
		printf("%s,%" PRId64 ",%" PRId64 ",%d\n",
		    pkt ? "frame" : "drain", frame->pts, ready, corrupt);
		++*count;
		if (corrupt)
			rtp_request();
		rc = pkt && !corrupt ? display_offer(frame) : 0;
		av_frame_unref(frame);
		if (rc < 0)
			return rc;
	}
	return rc == AVERROR(EAGAIN) || rc == AVERROR_EOF ? 0 : rc;
}

int
main(int argc, char **argv)
{
	struct deadline d = {0};
	AVFormatContext *in = NULL;
	AVCodecContext *ctx = NULL;
	AVDictionary *opts = NULL;
	const AVCodec *codec;
	AVPacket *pkt = NULL;
	AVFrame *frame = NULL;
	unsigned count = 0;
	int low, direct, trace, rc = AVERROR(ENOMEM);

	/* Bound the offset between the sender and receiver monotonic clocks. */
	if (argc == 2 && strcmp(argv[1], "--clock") == 0) {
		while (getchar() == '\n') {
			printf("%" PRId64 "\n", now_us());
			if (fflush(stdout) != 0)
				return 1;
		}
		return ferror(stdin) ? 1 : 0;
	}
	if ((argc < 3 || argc > 5) || (strcmp(argv[1], "default") != 0 &&
	    strcmp(argv[1], "slice") != 0)) {
		fprintf(stderr, "usage: %s --clock | default|slice "
		    "stream.sdp|trace|marker [card [plane|threads|render-node]]\n", argv[0]);
		return 2;
	}
	low = strcmp(argv[1], "slice") == 0;
	direct = strcmp(argv[2], "marker") == 0;
	trace = strcmp(argv[2], "trace") == 0;
	pkt = av_packet_alloc();
	frame = av_frame_alloc();
	if (!pkt || !frame)
		goto out;

	if (argc >= 4 && display_open(argv[3], argv[4])) {
		fprintf(stderr, "cannot open KMS output %s (errno %d)\n", argv[3], errno);
		rc = AVERROR(EIO);
		goto out;
	}
	d.start = now_us();
	AVIOInterruptCB cb = {stop, &d};
	if (!direct) {
		rc = AVERROR(ENOMEM);
		in = avformat_alloc_context();
		if (!in)
			goto out;
		in->interrupt_callback = cb;
		if (low)
			in->max_delay = 10000;
		if (av_dict_set(&opts, "protocol_whitelist", "file,udp,rtp", 0) < 0 ||
		    (low && av_dict_set(&opts, "buffer_size", "524288", 0) < 0))
			goto out;
		rc = avformat_open_input(&in, trace ? "stream.sdp" : argv[2],
		    av_find_input_format("sdp"), &opts);
		if (rc < 0)
			goto out;
		rc = AVERROR(EINVAL);
		if (opts || in->nb_streams != 1 ||
		    in->streams[0]->codecpar->codec_id != AV_CODEC_ID_H264 ||
		    in->streams[0]->time_base.num != 1 ||
		    in->streams[0]->time_base.den != 90000)
			goto out;
	}
	if (direct || trace) {
		rc = rtp_open(cb, trace);
		if (rc < 0)
			goto out;
	}
	rc = AVERROR_DECODER_NOT_FOUND;
	codec = avcodec_find_decoder(AV_CODEC_ID_H264);
	if (!codec)
		goto out;
	ctx = avcodec_alloc_context3(codec);
	if (!ctx) {
		rc = AVERROR(ENOMEM);
		goto out;
	}
	if (in) {
		rc = avcodec_parameters_to_context(ctx, in->streams[0]->codecpar);
		if (rc < 0)
			goto out;
	}
	ctx->pkt_timebase = (AVRational){1, 90000};
	ctx->max_pixels = 4096 * 2160;
	if (low) {
		ctx->thread_type = FF_THREAD_SLICE;
		ctx->thread_count = 4;
		ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;
	}
	rc = avcodec_open2(ctx, codec, NULL);
	if (rc < 0)
		goto out;
	printf("event,pts,monotonic_us,corrupt\n");
	fflush(stdout);
	for (;;) {
		rc = direct ? rtp_frame(pkt) : av_read_frame(in, pkt);
		if (rc < 0)
			break;
		d.last = now_us();
		printf("input,%" PRId64 ",%" PRId64 ",0\n", pkt->pts, d.last);
		rc = decode(ctx, pkt, frame, &count);
		av_packet_unref(pkt);
		/* A late join or a loss can leave units without parameter sets. */
		if (rc == AVERROR_INVALIDDATA)
			rtp_request();
		else if (rc < 0)
			goto out;
	}
	if (d.expired == 1) {
		rc = decode(ctx, NULL, frame, &count);
		if (!count && rc == 0)
			rc = AVERROR_INVALIDDATA;
	}
out:
	if (rtp_close())
		rc = AVERROR(EIO);
	if (display_close())
		rc = AVERROR(EIO);
	if (rc < 0)
		fprintf(stderr, "receive: %s\n", av_err2str(rc));
	av_frame_free(&frame);
	av_packet_free(&pkt);
	avcodec_free_context(&ctx);
	avformat_close_input(&in);
	av_dict_free(&opts);
	return rc < 0 || fflush(stdout) != 0;
}
