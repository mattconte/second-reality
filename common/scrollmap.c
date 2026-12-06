/*
 * The screen-to-text map for the scrollers drawn through position tables
 * (MNTSCRL, RAYSCRL): see scrollmap.h.
 */

#include <string.h>
#include <math.h>
#include "scrollmap.h"

#define W	320
#define H	200

static void dilate(unsigned char *m, int r)
{
	static unsigned char tmp[W * H];
	int x, y, d;

	for (y = 0; y < H; y++)
		for (x = 0; x < W; x++) {
			unsigned char v = 0;

			for (d = -r; d <= r && !v; d++)
				if (x + d >= 0 && x + d < W)
					v = m[y * W + x + d];
			tmp[y * W + x] = v;
		}
	for (y = 0; y < H; y++)
		for (x = 0; x < W; x++) {
			unsigned char v = 0;

			for (d = -r; d <= r && !v; d++)
				if (y + d >= 0 && y + d < H)
					v = tmp[(y + d) * W + x];
			m[y * W + x] = v;
		}
}

static void erode(unsigned char *m, int r)
{
	int i;

	for (i = 0; i < W * H; i++)
		m[i] = !m[i];
	dilate(m, r);
	for (i = 0; i < W * H; i++)
		m[i] = !m[i];
}

/* The covered pixels' regions, 8-connected: label 1 on */
static void label(int *lab, const unsigned char *cov)
{
	static int stack[W * H];
	int i, n = 0, sp, x, y, dx, dy;

	memset(lab, 0, W * H * sizeof *lab);
	for (i = 0; i < W * H; i++) {
		if (!cov[i] || lab[i])
			continue;
		lab[i] = ++n;
		stack[0] = i;
		for (sp = 1; sp > 0; ) {
			int j = stack[--sp];

			y = j / W;
			x = j % W;
			for (dy = -1; dy <= 1; dy++)
				for (dx = -1; dx <= 1; dx++) {
					int q = (y + dy) * W + x + dx;

					if (y + dy < 0 || y + dy >= H ||
					    x + dx < 0 || x + dx >= W ||
					    !cov[q] || lab[q])
						continue;
					lab[q] = n;
					stack[sp++] = q;
				}
		}
	}
}

void scroll_map(unsigned short *rgba, const unsigned char *const pos[3],
			const size_t size[3], int textw, int texth,
			const unsigned char *hide, int close, int regions)
{
	static float u[W * H], v[W * H], fu[W * H], fv[W * H];
	static unsigned char cov[W * H], near[W * H], band[W * H];
	static unsigned char ok[W * H], next[W * H];
	static int lab[W * H];
	int i, k, x, y, dx, dy, it;

	memset(cov, 0, sizeof cov);
	for (k = 0; k < 3; k++) {
		const unsigned char *p = pos[k], *end = pos[k] + size[k];

		for (i = 0; i < textw * texth && p + 2 <= end; i++) {
			int n = p[0] | p[1] << 8;

			for (p += 2; n > 0 && p + 2 <= end; n--, p += 2) {
				unsigned di = p[0] | p[1] << 8;

				if (di >= W * H)
					continue;
				cov[di] = 1;
				u[di] = i % textw - k / 3.0f;
				v[di] = i / textw;
			}
		}
	}

	if (regions)
		label(lab, cov);

	/* a plane through the covered pixels around, weighted */
	for (y = 0; y < H; y++)
		for (x = 0; x < W; x++) {
			double s0 = 0, sx = 0, sy = 0, sxx = 0, sxy = 0,
				syy = 0, su[3] = { 0 }, sv[3] = { 0 }, det;
			int n = 0;

			ok[y * W + x] = 0;
			if (regions && !cov[y * W + x])
				continue;
			for (dy = -4; dy <= 4; dy++)
				for (dx = -4; dx <= 4; dx++) {
					int j = (y + dy) * W + x + dx;
					double w;

					if (y + dy < 0 || y + dy >= H ||
					    x + dx < 0 || x + dx >= W || !cov[j] ||
					    (regions && lab[j] != lab[y * W + x]))
						continue;
					w = exp(-(dx * dx + dy * dy) / 8.0);
					n++;
					s0 += w;
					sx += w * dx;
					sy += w * dy;
					sxx += w * dx * dx;
					sxy += w * dx * dy;
					syy += w * dy * dy;
					su[0] += w * u[j];
					su[1] += w * u[j] * dx;
					su[2] += w * u[j] * dy;
					sv[0] += w * v[j];
					sv[1] += w * v[j] * dx;
					sv[2] += w * v[j] * dy;
				}
			det = s0 * (sxx * syy - sxy * sxy) -
				sx * (sx * syy - sxy * sy) +
				sy * (sx * sxy - sxx * sy);
			if (n < 6 || fabs(det) < 1e-6 * s0 * s0 * s0)
				continue;
			/* Cramer's rule, the constant term */
			fu[y * W + x] = (su[0] * (sxx * syy - sxy * sxy) -
				sx * (su[1] * syy - sxy * su[2]) +
				sy * (su[1] * sxy - sxx * su[2])) / det;
			fv[y * W + x] = (sv[0] * (sxx * syy - sxy * sxy) -
				sx * (sv[1] * syy - sxy * sv[2]) +
				sy * (sv[1] * sxy - sxx * sv[2])) / det;
			ok[y * W + x] = 1;
		}

	/* the band: the covered pixels and the hiding ones near them,
	   closed over the gaps */
	memcpy(near, cov, sizeof near);
	dilate(near, 12);
	for (i = 0; i < W * H; i++)
		band[i] = cov[i] || (hide && near[i] && hide[i]);
	dilate(band, close);
	erode(band, close);

	/* the map filled in where the fit had too little, out from it, a
	   pixel beyond the band for the filtering */
	memcpy(near, band, sizeof near);
	dilate(near, 2);
	for (it = 0; it < 64; it++) {
		int changed = 0;

		memcpy(next, ok, sizeof next);
		for (y = 0; y < H; y++)
			for (x = 0; x < W; x++) {
				float au = 0, av = 0;
				int n = 0;

				i = y * W + x;
				if (ok[i] || !near[i])
					continue;
				for (dy = -1; dy <= 1; dy++)
					for (dx = -1; dx <= 1; dx++) {
						int j = (y + dy) * W + x + dx;

						if (y + dy < 0 || y + dy >= H ||
						    x + dx < 0 || x + dx >= W ||
						    !ok[j])
							continue;
						au += fu[j];
						av += fv[j];
						n++;
					}
				if (n) {
					fu[i] = au / n;
					fv[i] = av / n;
					next[i] = 1;
					changed = 1;
				}
			}
		memcpy(ok, next, sizeof ok);
		if (!changed)
			break;
	}

	for (i = 0; i < W * H; i++) {
		float a = ok[i] ? fu[i] : 0, b = ok[i] ? fv[i] : 0;

		a = (a + 256) * 64;
		b = (b + 256) * 64;
		rgba[i * 4 + 0] = a < 0 ? 0 : a > 65535 ? 65535 : a + 0.5f;
		rgba[i * 4 + 1] = b < 0 ? 0 : b > 65535 ? 65535 : b + 0.5f;
		rgba[i * 4 + 2] = band[i] && ok[i] ? 65535 : 0;
		rgba[i * 4 + 3] = 65535;
	}
}
