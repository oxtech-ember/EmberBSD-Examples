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

#include "gles.h"

static int render = -1, width, height, src_w, src_h;
static struct gbm_device *gbm;
static EGLDisplay dpy = EGL_NO_DISPLAY;
static EGLContext ctx = EGL_NO_CONTEXT;
static GLuint program, tex[3], fbo[2];
static PFNGLEGLIMAGETARGETRENDERBUFFERSTORAGEOESPROC image_storage;

/* The first row of a linear scanout buffer is also the first texture row. */
static const char vertex[] =
    "#version 300 es\n"
    "out vec2 uv;\n"
    "void main() {\n"
    "    uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
    "    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

static const char fragment[] =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 uv;\n"
    "uniform sampler2D y, u, v;\n"
    "uniform vec4 matrix;\n"
    "out vec4 rgb;\n"
    "void main() {\n"
    "    float l = (texture(y, uv).r - 16.0/255.0) * (255.0/219.0);\n"
    "    vec2 c = vec2(texture(u, uv).r, texture(v, uv).r) - 128.0/255.0;\n"
    "    rgb = vec4(l + vec3(matrix.x*c.y, dot(matrix.yz, c), matrix.w*c.x), 1.0);\n"
    "}\n";

static int
attach(GLenum type, const char *src)
{
	GLuint shader = glCreateShader(type);
	GLint ok = 0;
	char log[512] = "";

	glShaderSource(shader, 1, &src, NULL);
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

int
gles_open(const char *path, int w, int h)
{
	const EGLint attrs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
	const char *names[] = {"y", "u", "v"};
	GLint ok = 0;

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
	program = glCreateProgram();
	if (!image_storage || attach(GL_VERTEX_SHADER, vertex) ||
	    attach(GL_FRAGMENT_SHADER, fragment))
		return -1;
	glLinkProgram(program);
	glGetProgramiv(program, GL_LINK_STATUS, &ok);
	if (!ok)
		return -1;
	glUseProgram(program);
	glGenTextures(3, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (int i = 0; i < 3; i++) {
		glUniform1i(glGetUniformLocation(program, names[i]), i);
		glActiveTexture(GL_TEXTURE0 + (unsigned)i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	return glGetError() == GL_NO_ERROR ? 0 : -1;
}

static int
target(unsigned index, int fd, uint32_t pitch)
{
	const EGLAttrib attrs[] = {
		EGL_WIDTH, width, EGL_HEIGHT, height,
		EGL_LINUX_DRM_FOURCC_EXT, DRM_FORMAT_XRGB8888,
		EGL_DMA_BUF_PLANE0_FD_EXT, fd,
		EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
		EGL_DMA_BUF_PLANE0_PITCH_EXT, pitch, EGL_NONE
	};
	EGLImage image;
	GLuint rb;

	image = eglCreateImage(dpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT,
	    NULL, attrs);
	if (image == EGL_NO_IMAGE)
		return -1;
	glGenRenderbuffers(1, &rb);
	glBindRenderbuffer(GL_RENDERBUFFER, rb);
	image_storage(GL_RENDERBUFFER, image);
	eglDestroyImage(dpy, image);
	glGenFramebuffers(1, &fbo[index]);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo[index]);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
	    GL_RENDERBUFFER, rb);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteRenderbuffers(1, &rb);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo[index]);
	return glCheckFramebufferStatus(GL_FRAMEBUFFER) ==
	    GL_FRAMEBUFFER_COMPLETE ? 0 : -1;
}

int
gles_draw(const AVFrame *f, unsigned i, int fd, uint32_t pitch, int w, int h)
{
	if (f->format != AV_PIX_FMT_YUV420P || f->color_range == AVCOL_RANGE_JPEG ||
	    (f->width & 1) || (f->height & 1))
		return -1;
	if (!fbo[i] && target(i, fd, pitch))
		return -1;
	glBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
	glViewport((width - w) / 2, (height - h) / 2, w, h);
	glClear(GL_COLOR_BUFFER_BIT);
	GLint matrix = glGetUniformLocation(program, "matrix");
	switch (f->colorspace) {
	case AVCOL_SPC_BT709:
		glUniform4f(matrix, 1.793f, -0.213f, -0.533f, 2.112f);
		break;
	case AVCOL_SPC_UNSPECIFIED:
	case AVCOL_SPC_BT470BG:
	case AVCOL_SPC_SMPTE170M:
		glUniform4f(matrix, 1.596f, -0.392f, -0.813f, 2.017f);
		break;
	default:
		return -1;
	}
	for (unsigned j = 0; j < 3; j++) {
		int x = f->width >> (j != 0), y = f->height >> (j != 0);
		if (f->linesize[j] < x)
			return -1;
		glActiveTexture(GL_TEXTURE0 + j);
		glPixelStorei(GL_UNPACK_ROW_LENGTH, f->linesize[j]);
		if (src_w != f->width || src_h != f->height)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, x, y, 0,
			    GL_RED, GL_UNSIGNED_BYTE, NULL);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, x, y, GL_RED,
		    GL_UNSIGNED_BYTE, f->data[j]);
	}
	src_w = f->width;
	src_h = f->height;
	glDrawArrays(GL_TRIANGLES, 0, 3);
	GLsync fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
	if (!fence)
		return -1;
	GLenum rc = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 2000000000);
	glDeleteSync(fence);
	return (rc == GL_ALREADY_SIGNALED || rc == GL_CONDITION_SATISFIED) &&
	    glGetError() == GL_NO_ERROR ? 0 : -1;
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
	if (gbm)
		gbm_device_destroy(gbm);
	if (render >= 0)
		close(render);
}
