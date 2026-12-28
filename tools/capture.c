// SPDX-License-Identifier: GPL-2.0-only
/* Capture test for the Allwinner VIN camera node. Saves the last of FRAMES
 * frames as raw NV12 and prints each step, so a crash can be placed.
 *
 *   capture /dev/video0 1296 972 90 out.nv12
 *
 * Build with -DWITH_ISP -lAWIspApi to run Allwinner's image processing library
 * (auto exposure and white balance), or without both for a bare capture.
 *
 * It selects the input before anything else. Reading settings from the vendor
 * framework before that is the suspected cause of a full freeze. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef WITH_ISP
#include <AWIspApi.h>
#include <dlfcn.h>
/* The ISP library has no OV5647 settings and borrows the OV13850's. Their
 * exposure table stops at 1/10 s and 15.6x gain, so dim rooms look dark and the
 * frame rate drops. Replace the copy in this program's memory with one that
 * stops at 1/20 s and 62.5x. The library's files don't change.
 * Each row: longest and shortest exposure as 1/n s, gain range (256 = 1x), iris.
 * All six rows must be filled, or the gain drops to 1x. */
static void allow_dim_light(void)
{
	static const int table[6][6] = {
		{ 18000, 30, 256, 256, 266, 266 }, { 30, 30, 256, 1024, 266, 266 },
		{ 30, 20, 1024, 1024, 266, 266 }, { 20, 20, 1024, 2048, 266, 266 },
		{ 20, 20, 2048, 4096, 266, 266 }, { 20, 20, 4096, 16000, 266, 266 },
	};
	static const int head[4] = { 18000, 30, 256, 256 };	/* how the old table starts */
	static const char *const names[] = {
		"ov13850_mipi_isp_3a_settings", "ov13850_mipi_video_isp_3a_settings",
		"ov13850_mipi_capture_isp_3a_settings",
	};
	const int words = 2724 / 4;	/* size of each settings block */
	int done = 0;

	for (unsigned k = 0; k < sizeof(names) / sizeof(names[0]); k++) {
		int *p = dlsym(RTLD_DEFAULT, names[k]);
		for (int i = 0; p && i + 36 <= words; i++)
			if (!memcmp(p + i, head, sizeof(head))) {
				memcpy(p + i, table, sizeof(table));
				i += 35;
				done++;
			}
	}
	printf("  exposure tables replaced: %d\n", done);
	if (!done) printf("  dim rooms will look dark\n");
}
#endif
#define T V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE
static void step(const char *s) { printf("%s\n", s); fflush(stdout); fsync(1); }
static int io(int fd, unsigned long rq, void *a, const char *n)
{
	step(n);
	int r = ioctl(fd, rq, a);
	if (r) { printf("  %s failed: %s\n", n, strerror(errno)); fflush(stdout); fsync(1); }
	return r;
}
int main(int c, char **v)
{
	if (c != 6 || atoi(v[4]) < 1) { fprintf(stderr, "usage: %s DEV WIDTH HEIGHT FRAMES OUT.nv12\n", v[0]); return 2; }
	int W = atoi(v[2]), H = atoi(v[3]), N = atoi(v[4]), got = 0, rc = 1;
	void *mem[4][3]; size_t len[4][3]; unsigned np;
	step("open");
	int fd = open(v[1], O_RDWR | O_NONBLOCK);
	if (fd < 0) { perror("open"); return 1; }
	int in = 0;
	if (io(fd, VIDIOC_S_INPUT, &in, "S_INPUT")) return 1;
	struct v4l2_streamparm p = { .type = T };
	p.parm.capture.timeperframe.numerator = 1;
	p.parm.capture.timeperframe.denominator = 30;
	p.parm.capture.capturemode = 2;
	io(fd, VIDIOC_S_PARM, &p, "S_PARM");
	struct v4l2_format f = { .type = T };
	f.fmt.pix_mp.width = W; f.fmt.pix_mp.height = H;
	f.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_NV12; f.fmt.pix_mp.field = V4L2_FIELD_NONE;
	if (io(fd, VIDIOC_S_FMT, &f, "S_FMT") || io(fd, VIDIOC_G_FMT, &f, "G_FMT")) return 1;
	np = f.fmt.pix_mp.num_planes;
	printf("  got %ux%u planes=%u\n", f.fmt.pix_mp.width, f.fmt.pix_mp.height, np);
	if (np < 1 || np > 3) return 1;
	struct v4l2_requestbuffers rb = { .count = 4, .type = T, .memory = V4L2_MEMORY_MMAP };
	if (io(fd, VIDIOC_REQBUFS, &rb, "REQBUFS")) return 1;
	for (unsigned i = 0; i < rb.count && i < 4; i++) {
		struct v4l2_plane pl[3] = {0};
		struct v4l2_buffer b = { .index = i, .type = T, .memory = V4L2_MEMORY_MMAP, .length = np, .m.planes = pl };
		if (io(fd, VIDIOC_QUERYBUF, &b, "QUERYBUF")) return 1;
		for (unsigned j = 0; j < np; j++) {
			len[i][j] = pl[j].length;
			mem[i][j] = mmap(0, pl[j].length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, pl[j].m.mem_offset);
			if (mem[i][j] == MAP_FAILED) { perror("mmap"); return 1; }
		}
		if (io(fd, VIDIOC_QBUF, &b, "QBUF")) return 1;
	}
#ifdef WITH_ISP
	step("isp init");
	allow_dim_light();
	AWIspApi *isp = CreateAWIspApi();
	int id = -1, node = 0;
	if (strstr(v[1], "video")) node = atoi(strstr(v[1], "video") + 5);
	if (isp && isp->ispApiInit() >= 0) id = isp->ispGetIspId(node);
	printf("  isp id %d\n", id);
	if (id >= 0) { step("isp start"); isp->ispStart(id); }
#endif
	int t = T;
	if (io(fd, VIDIOC_STREAMON, &t, "STREAMON")) return 1;
	while (got < N) {
		struct pollfd pf = { .fd = fd, .events = POLLIN };
		if (poll(&pf, 1, 3000) <= 0) { step("  no frame within 3 s"); break; }
		struct v4l2_plane pl[3] = {0};
		struct v4l2_buffer b = { .type = T, .memory = V4L2_MEMORY_MMAP, .length = np, .m.planes = pl };
		if (ioctl(fd, VIDIOC_DQBUF, &b)) { if (errno == EAGAIN) continue; perror("DQBUF"); break; }
		if (++got == 1) step("first frame");
		if (got == N) {
			FILE *o = fopen(v[5], "wb");
			size_t left = (size_t)W * H * 3 / 2;
			for (unsigned j = 0; o && j < np; j++) {
				size_t n = np == 1 ? left : (j ? (size_t)W * H / 2 : (size_t)W * H);
				if (n > len[b.index][j]) n = len[b.index][j];
				fwrite(mem[b.index][j], 1, n, o);
			}
			if (o) { fclose(o); rc = 0; }
		}
		ioctl(fd, VIDIOC_QBUF, &b);
	}
	printf("frames=%d\n", got);
	io(fd, VIDIOC_STREAMOFF, &t, "STREAMOFF");
#ifdef WITH_ISP
	if (id >= 0) { step("isp stop"); isp->ispWaitToExit(id); isp->ispApiUnInit(); DestroyAWIspApi(isp); }
#endif
	step("close");
	close(fd);
	step("done");
	return rc;
}
