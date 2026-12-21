/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 EmberBSD contributors (AI-assisted).
 * One EGL context, owned by the display worker.
 */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <drm_fourcc.h>
#include <gbm.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <libavutil/imgutils.h>

#include "gles.h"
#include "display.h"

static int render = -1, width, height;
static struct gbm_device *gbm;
static EGLDisplay dpy = EGL_NO_DISPLAY;
static EGLContext ctx = EGL_NO_CONTEXT;
static PFNEGLDUPNATIVEFENCEFDANDROIDPROC export_fence;
static PFNGLEGLIMAGETARGETTEXTURE2DOESPROC image_texture;
static PFNGLEGLIMAGETARGETRENDERBUFFERSTORAGEOESPROC image_storage;
static GLuint programs[2];

struct target {
	struct gbm_bo *bo;
	GLuint fbo, tex[3];
	struct surface planes[3];
	int src_w, src_h;
};
static struct target targets[DISPLAY_BUFFERS];

/* The first row of a linear scanout buffer is also the first texture row. */
static const char vertex[] =
    "out vec2 uv;\n"
    "void main() {\n"
    "    uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
    "    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char fragment[] =
    "precision highp float;\n"
    "in vec2 uv;\n"
    "uniform sampler2D y, u, v;\n"
    "out vec4 rgb;\n"
    "void main() {\n"
    "    float l = (texture(y, uv).r - 16.0/255.0) * (255.0/219.0);\n"
    "    vec2 c = vec2(texture(u, uv).r, texture(v, uv).r) - 128.0/255.0;\n"
    "    rgb = vec4(l + vec3(COEFF.x*c.y, dot(COEFF.yz, c), COEFF.w*c.x), 1.0);\n"
    "}\n";

static int
attach(GLuint program, GLenum type, const char *src, const char *coeff)
{
	GLuint shader = glCreateShader(type);
	GLint ok = 0;
	char log[512] = "";
	const char *parts[] = {"#version 300 es\n", coeff, src};

	glShaderSource(shader, 3, parts, NULL);
	glCompileShader(shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (ok) {
		glAttachShader(program, shader);
	} else {
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		fprintf(stderr, "shader: %s\n", log);
	}
	glDeleteShader(shader);
	return ok ? 0 : -1;
}

/* Constant coefficients let the compiler fold the color transform. */
static GLuint
converter(int bt709)
{
	const char *coeff = bt709 ?
	    "#define COEFF vec4(1.793,-0.213,-0.533,2.112)\n" :
	    "#define COEFF vec4(1.596,-0.392,-0.813,2.017)\n";
	GLuint program = glCreateProgram();
	GLint ok = 0;

	if (!program || attach(program, GL_VERTEX_SHADER, vertex, "") ||
	    attach(program, GL_FRAGMENT_SHADER, fragment, coeff))
		return 0;
	glLinkProgram(program);
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	if (!ok)
		return 0;
	glUseProgram(program);
	glUniform1i(glGetUniformLocation(program, "y"), 0);
	glUniform1i(glGetUniformLocation(program, "u"), 1);
	glUniform1i(glGetUniformLocation(program, "v"), 2);
	return program;
}

int
gles_open(const char *path, int w, int h)
{
	const EGLint attrs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};

	width = w;
	height = h;
	render = open(path, O_RDWR | O_CLOEXEC);
	if (render < 0 || !(gbm = gbm_create_device(render)))
		return -1;
	dpy = eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR, gbm, NULL);
	if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, NULL, NULL))
		return -1;
	ctx = eglCreateContext(dpy, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, attrs);
	if (ctx == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, EGL_NO_SURFACE,
	    EGL_NO_SURFACE, ctx))
		return -1;
	const char *name = (const char *)glGetString(GL_RENDERER);
	if (!name)
		return -1;
	fprintf(stderr, "GLES renderer: %s\n", name);
	if (strstr(name, "llvmpipe") || strstr(name, "softpipe"))
		return -1;
	image_storage = (PFNGLEGLIMAGETARGETRENDERBUFFERSTORAGEOESPROC)
	    eglGetProcAddress("glEGLImageTargetRenderbufferStorageOES");
	export_fence = (PFNEGLDUPNATIVEFENCEFDANDROIDPROC)
	    eglGetProcAddress("eglDupNativeFenceFDANDROID");
	const char *ext = eglQueryString(dpy, EGL_EXTENSIONS);
	if (!ext || !strstr(ext, "EGL_ANDROID_native_fence_sync") ||
	    !strstr(ext, "EGL_EXT_image_dma_buf_import") || !export_fence)
		return -1;
	image_texture = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)
	    eglGetProcAddress("glEGLImageTargetTexture2DOES");
	if (!image_storage || !image_texture)
		return -1;
	return glGetError() == GL_NO_ERROR ? 0 : -1;
}

static EGLImage
image_from_fd(int fd, uint32_t format, int w, int h, uint32_t pitch)
{
	const EGLAttrib attrs[] = {
		EGL_WIDTH, w, EGL_HEIGHT, h,
		EGL_LINUX_DRM_FOURCC_EXT, format,
		EGL_DMA_BUF_PLANE0_FD_EXT, fd,
		EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
		EGL_DMA_BUF_PLANE0_PITCH_EXT, pitch, EGL_NONE
	};

	return eglCreateImage(dpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT,
	    NULL, attrs);
}

static int
target(struct target *t, int fd, uint32_t pitch)
{
	GLuint rb;
	EGLImage image = image_from_fd(fd, DRM_FORMAT_XRGB8888,
	    width, height, pitch);

	if (image == EGL_NO_IMAGE)
		return -1;
	glGenTextures(3, t->tex);
	for (unsigned i = 0; i < 3; i++) {
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, t->tex[i]);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glGenRenderbuffers(1, &rb);
	glBindRenderbuffer(GL_RENDERBUFFER, rb);
	image_storage(GL_RENDERBUFFER, image);
	eglDestroyImage(dpy, image);
	glGenFramebuffers(1, &t->fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
	    GL_RENDERBUFFER, rb);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteRenderbuffers(1, &rb);
	glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
	return glCheckFramebufferStatus(GL_FRAMEBUFFER) ==
	    GL_FRAMEBUFFER_COMPLETE ? 0 : -1;
}

/* Allocate on the producer. KMS imports the same linear image. */
int
gles_buffer(unsigned i, uint32_t *pitch)
{
	struct target *t = &targets[i];
	int fd;

	t->bo = gbm_bo_create(gbm, (uint32_t)width, (uint32_t)height,
	    GBM_FORMAT_XRGB8888, GBM_BO_USE_LINEAR | GBM_BO_USE_RENDERING);
	if (!t->bo)
		return -1;
	fd = gbm_bo_get_fd(t->bo);
	if (fd < 0)
		return -1;
	*pitch = gbm_bo_get_stride(t->bo);
	if (target(t, fd, *pitch)) {
		close(fd);
		return -1;
	}
	return fd;
}

int
gles_draw(const AVFrame *f, unsigned i, int w, int h)
{
	struct target *t = &targets[i];
	int bt709 = f->colorspace == AVCOL_SPC_BT709;
	EGLSync sync;
	int fd;

	if (f->format != AV_PIX_FMT_YUV420P || f->color_range == AVCOL_RANGE_JPEG ||
	    (f->width & 1) || (f->height & 1))
		return -1;
	glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
	glViewport((width - w) / 2, (height - h) / 2, w, h);
	glClear(GL_COLOR_BUFFER_BIT);
	if (!bt709 && f->colorspace != AVCOL_SPC_BT470BG &&
	    f->colorspace != AVCOL_SPC_SMPTE170M &&
	    f->colorspace != AVCOL_SPC_UNSPECIFIED)
		return -1;
	if (!programs[bt709]) {
		programs[bt709] = converter(bt709);
		if (!programs[bt709])
			return -1;
	}
	glUseProgram(programs[bt709]);
	for (unsigned j = 0; j < 3; j++) {
		int x = f->width >> (j != 0), y = f->height >> (j != 0);
		if (f->linesize[j] < x)
			return -1;
		glActiveTexture(GL_TEXTURE0 + j);
		glBindTexture(GL_TEXTURE_2D, t->tex[j]);
		if (t->src_w != f->width || t->src_h != f->height) {
			EGLImage image;
			int dma = display_plane(&t->planes[j], x, y);

			if (dma < 0)
				return -1;
			image = image_from_fd(dma, DRM_FORMAT_R8, x, y,
			    t->planes[j].pitch);
			close(dma);
			if (image == EGL_NO_IMAGE)
				return -1;
			image_texture(GL_TEXTURE_2D, image);
			eglDestroyImage(dpy, image);
		}
		av_image_copy_plane(t->planes[j].pixels,
		    (int)t->planes[j].pitch, f->data[j], f->linesize[j], x, y);
	}
	t->src_w = f->width;
	t->src_h = f->height;
	glDrawArrays(GL_TRIANGLES, 0, 3);
	if (glGetError() != GL_NO_ERROR)
		return -1;
	sync = eglCreateSync(dpy, EGL_SYNC_NATIVE_FENCE_ANDROID, NULL);
	if (sync == EGL_NO_SYNC)
		return -1;
	glFlush();
	fd = export_fence(dpy, sync);
	eglDestroySync(dpy, sync);
	return fd;
}

void
gles_close(void)
{
	if (dpy != EGL_NO_DISPLAY) {
		eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		if (ctx != EGL_NO_CONTEXT)
			eglDestroyContext(dpy, ctx);
		eglTerminate(dpy);
	}
	for (unsigned i = 0; i < DISPLAY_BUFFERS; i++) {
		struct target *t = &targets[i];

		for (unsigned j = 0; j < 3; j++)
			display_unmap(&t->planes[j]);
		if (t->bo)
			gbm_bo_destroy(t->bo);
	}
	if (gbm)
		gbm_device_destroy(gbm);
	if (render >= 0)
		close(render);
}
