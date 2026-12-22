/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 EmberBSD contributors (AI-assisted).
 * One fixed RFC 6184 stream. See stream.sdp and measure.py.
 */
#include <sys/socket.h>
#include <sys/time.h>

#include <netinet/in.h>

#include <errno.h>
#include <inttypes.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <libavutil/intreadwrite.h>

#include "display.h"
#include "rtp.h"

#define MTU 1500
#define MAX_FRAME (4 * 1024 * 1024)

static int fd = -1;
static AVIOInterruptCB stop;
static atomic_int done;
static int tracing, failure;
static uint32_t base, source;
static struct sockaddr_in peer;
static pthread_t thread;

static void *relay(void *);

int
rtp_open(AVIOInterruptCB cb, int trace)
{
	struct sockaddr_in addr = {
		.sin_family = AF_INET, .sin_port = htons(trace ? 51322 : 51320)
	};
	int size = 524288, on = 1;

	stop = cb;
	fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &size, sizeof(size)) ||
	    setsockopt(fd, SOL_SOCKET, SO_TIMESTAMP, &on, sizeof(on)) ||
	    bind(fd, (struct sockaddr *)&addr, sizeof(addr)))
		return AVERROR(errno);
	if (trace) {
		int rc = pthread_create(&thread, NULL, relay, NULL);
		if (rc)
			return AVERROR(rc);
		tracing = 1;
	}
	return 0;
}

int
rtp_close(void)
{
	if (tracing) {
		atomic_store(&done, 1);
		pthread_join(thread, NULL);
	}
	if (fd >= 0)
		close(fd);
	return failure;
}

/* Translate the socket timestamp to the receiver's monotonic clock. */
static int64_t
arrival(struct msghdr *msg)
{
	struct timeval rx, now;

	for (struct cmsghdr *c = CMSG_FIRSTHDR(msg); c; c = CMSG_NXTHDR(msg, c)) {
		if (c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_TIMESTAMP ||
		    c->cmsg_len < CMSG_LEN(sizeof(rx)))
			continue;
		memcpy(&rx, CMSG_DATA(c), sizeof(rx));
		if (gettimeofday(&now, NULL) == 0)
			return now_us() - (now.tv_sec - rx.tv_sec) * INT64_C(1000000)
			    - (now.tv_usec - rx.tv_usec);
	}
	return -1;
}

static int
rtp_read(uint8_t *buf, int trace)
{
	union {
		struct cmsghdr align;
		uint8_t bytes[CMSG_SPACE(sizeof(struct timeval))];
	} control;
	static int started;
	struct sockaddr_in from;
	struct pollfd pfd = {.fd = fd, .events = POLLIN};

	while (trace ? !atomic_load(&done) : !stop.callback(stop.opaque)) {
		struct iovec iov = {buf, MTU};
		struct msghdr msg = {
			.msg_name = &from, .msg_namelen = sizeof(from),
			.msg_iov = &iov, .msg_iovlen = 1,
			.msg_control = control.bytes, .msg_controllen = sizeof(control)
		};
		int rc = poll(&pfd, 1, 50);
		if (rc < 0 && errno != EINTR)
			return AVERROR(errno);
		if (rc <= 0)
			continue;
		ssize_t n = recvmsg(fd, &msg, MSG_DONTWAIT);
		if (n < 0) {
			if (errno == EINTR || errno == EAGAIN)
				continue;
			return AVERROR(errno);
		}
		if (n <= 12 || n > MTU || (msg.msg_flags & MSG_TRUNC) ||
		    buf[0] != 0x80 || (buf[1] & 127) != 96)
			continue;
		if (!started) {
			base = AV_RB32(buf + 4);
			source = AV_RB32(buf + 8);
			started = 1;
		}
		if (AV_RB32(buf + 8) != source)
			continue;
		peer = from;
		if (buf[1] & 128) {
			int64_t t = arrival(&msg);
			if (t < 0)
				return AVERROR(EIO);
			printf("marker,%" PRIu32 ",%" PRId64 ",0\n",
			    AV_RB32(buf + 4) - base, t);
		}
		return (int)n;
	}
	return AVERROR_EXIT;
}

/*
 * Ask the sender for an IDR picture with a reduced-size RTCP PLI on the RTP
 * port (RFC 4585, RFC 5506, RFC 5761).
 * Without it the picture returns only at the next periodic IDR.
 */
void
rtp_request(void)
{
	static int64_t last;
	int64_t now = now_us();
	uint8_t pli[12] = {0x81, 206, 0, 2};

	if (fd < 0 || tracing || !peer.sin_port || now - last < 100000)
		return;
	last = now;
	AV_WB32(pli + 4, source + 1);
	AV_WB32(pli + 8, source);
	/* A lost request is repeated for the next bad unit. */
	(void)sendto(fd, pli, sizeof(pli), 0, (struct sockaddr *)&peer,
	    sizeof(peer));
	printf("request,0,%" PRId64 ",0\n", now);
}

/* Keep the normal demuxer and its socket intact for the control run. */
static void *
relay(void *unused)
{
	struct sockaddr_in dst = {
		.sin_family = AF_INET, .sin_port = htons(51320),
		.sin_addr.s_addr = htonl(INADDR_LOOPBACK)
	};
	uint8_t buf[MTU] = {0};
	int n;

	(void)unused;
	while ((n = rtp_read(buf, 1)) > 0) {
		if (sendto(fd, buf, (size_t)n, 0, (struct sockaddr *)&dst,
		    sizeof(dst)) != n)
			break;
	}
	failure = n != AVERROR_EXIT;
	return NULL;
}

/* Append one complete NAL or fragment to the Annex B access unit. */
static int
append(AVPacket *p, const uint8_t *src, int len, int header)
{
	int pos = p->size, extra = header ? 5 : 0;

	if (len < 0 || len > MAX_FRAME - pos - extra)
		return AVERROR_INVALIDDATA;
	int rc = av_grow_packet(p, len + extra);
	if (rc < 0)
		return rc;
	if (header) {
		AV_WB32(p->data + pos, 1);
		p->data[pos + 4] = (uint8_t)header;
	}
	memcpy(p->data + pos + extra, src, (size_t)len);
	return 0;
}

static int
payload(AVPacket *p, const uint8_t *s, int n, int *fragment)
{
	int type = s[0] & 31;

	if ((s[0] & 128) || (*fragment && type != 28))
		return AVERROR_INVALIDDATA;
	if (type >= 1 && type <= 23)
		return append(p, s + 1, n - 1, s[0]);
	if (type == 28 && n > 2) {
		int start = s[1] & 128, end = s[1] & 64;
		int h = (s[0] & 224) | (s[1] & 31);

		if (!(h & 31) || (h & 31) > 23 || (s[1] & 32) ||
		    (start ? (*fragment || end) : *fragment != h))
			return AVERROR_INVALIDDATA;
		*fragment = end ? 0 : h;
		return append(p, s + 2, n - 2, start ? h : 0);
	}
	if (type != 24 || n < 4)
		return AVERROR_INVALIDDATA;
	for (int off = 1; off < n;) {
		if (n - off < 3)
			return AVERROR_INVALIDDATA;
		int len = AV_RB16(s + off);
		off += 2;
		int h = s[off];
		if (!len || len > n - off || (h & 128) ||
		    !(h & 31) || (h & 31) > 23)
			return AVERROR_INVALIDDATA;
		int rc = append(p, s + off + 1, len - 1, h);
		if (rc < 0)
			return rc;
		off += len;
	}
	return 0;
}

int
rtp_frame(AVPacket *p)
{
	static uint16_t next;
	static int started;
	uint8_t buf[MTU] = {0};
	int fragment = 0, bad = 0;

	for (;;) {
		int n = rtp_read(buf, 0);
		if (n <= 12)
			return n < 0 ? n : AVERROR_INVALIDDATA;
		uint16_t seq = AV_RB16(buf + 2);
		uint32_t stamp = AV_RB32(buf + 4);
		if (!started) {
			next = seq;
			started = 1;
		}
		if (seq != next || (p->size && p->pts != stamp - base))
			bad = 1;
		next = (uint16_t)(seq + 1);
		if (!bad) {
			int rc = payload(p, buf + 12, n - 12, &fragment);
			if (rc == AVERROR(ENOMEM))
				return rc;
			bad = rc < 0;
		}
		p->pts = stamp - base;
		if (!(buf[1] & 128))
			continue;
		if (!bad && !fragment)
			return 0;
		fprintf(stderr, "discard incomplete access unit at %" PRId64 "\n", p->pts);
		av_packet_unref(p);
		fragment = bad = 0;
		rtp_request();
	}
}
