precision mediump float;

uniform vec3	iResolution;		// viewport resolution (in pixels)
uniform float	iGlobalTime;		// frames since the plasma started

#define PI 3.1415926535
#define DPII (PI*2.0)

uniform float	uPlasma;		// the plasma shown, 0 to 2
uniform float	uDrop;			// frames into its drop, or -1

// The frames since this plasma started (set by main.c, which follows
// the original's timetable on the music frame counter)
int GetPerPlasmaTime(int t)
{
	return t;
}

int GetPlasmaIndex(int t)
{
	return int(uPlasma);
}

int GetYOffset(int t)
{
	int nResult = 60;

	if (uDrop >= 0.0) {
		t = int(uDrop);
		nResult = t * t / 4 * 43 / 128 + 60;
	}

	return nResult;
}

float FadeColourComponent(float c, int t)
{
	float fResult = c;
	float fProportion = 0.0;

	if (uPlasma < 0.5 && t < 128) {
		// For plasma 1, fade from white to the palette.
		fProportion = float(t) / 127.0;
		fResult = (fProportion * c) + ((1.0 - fProportion) * 1.0);
	} else if (uPlasma > 0.5 && t < 32) {
		// For the others, fade from black to the palette.
		fProportion = float(t) / 31.0;
		fResult = (fProportion * c) + ((1.0 - fProportion) * 0.0);
	}

	return fResult;
}

int GetInitialL1(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 1000;
	} else if (nPlasmaIndex == 1) {
		return 1000;
	} else /* if (nPlasmaIndex == 2) */ {
		return 3500;
	}
}
int GetInitialL2(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 2000;
	} else if (nPlasmaIndex == 1) {
		return 2000;
	} else /* if (nPlasmaIndex == 2) */ {
		return 1000;
	}
}

int GetInitialL3(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 3000;
	} else if (nPlasmaIndex == 1) {
		return 4000;
	} else /* if (nPlasmaIndex == 2) */ {
		return 3000;
	}
}

int GetInitialL4(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 4000;
	} else if (nPlasmaIndex == 1) {
		return 4000;
	} else /* if (nPlasmaIndex == 2) */ {
		return 1000;
	}
}

int GetInitialK1(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 3500;
	} else if (nPlasmaIndex == 1) {
		return 1500;
	} else /* if (nPlasmaIndex == 2) */ {
		return 3500;
	}
}

int GetInitialK2(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 2300;
	} else if (nPlasmaIndex == 1) {
		return 2300;
	} else /* if (nPlasmaIndex == 2) */ {
		return 3300;
	}
}

int GetInitialK3(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 3900;
	} else if (nPlasmaIndex == 1) {
		return 3900;
	} else /* if (nPlasmaIndex == 2) */ {
		return 2900;
	}
}

int GetInitialK4(int nPlasmaIndex)
{
	if (nPlasmaIndex == 0) {
		return 3670;
	} else if (nPlasmaIndex == 1) {
		return 1670;
	} else /* if (nPlasmaIndex == 2) */ {
		return 2670;
	}
}

int GetC1(int nXOffset0or1, int t)
{
	int nPlasmaIndex = GetPlasmaIndex(t);
	t = GetPerPlasmaTime(t);

	int nResult = 0;
	if (nXOffset0or1 == 0) {
		nResult = GetInitialK1(nPlasmaIndex) + (-3 * t);
	} else {
		nResult = GetInitialL1(nPlasmaIndex) + (-1 * t);
	}
	
	float fResult = float(nResult);
	fResult = mod(fResult, 4096.0);

	if (fResult < 0.0) {
		fResult += 4096.0;
	}

	return int(fResult);
}

int GetC2(int nXOffset0or1, int t)
{
	int nPlasmaIndex = GetPlasmaIndex(t);
	t = GetPerPlasmaTime(t);

	int nResult = 0;
	if (nXOffset0or1 == 0) {
		nResult = GetInitialK2(nPlasmaIndex) + (-2 * t);
	} else {
		nResult = GetInitialL2(nPlasmaIndex) + (-2 * t);
	}
	
	float fResult = float(nResult);
	fResult = mod(fResult, 4096.0);

	if (fResult < 0.0) {
		fResult += 4096.0;
	}

	return int(fResult);
}

int GetC3(int nXOffset0or1, int t)
{
	int nPlasmaIndex = GetPlasmaIndex(t);
	t = GetPerPlasmaTime(t);

	int nResult = 0;
	if (nXOffset0or1 == 0) {
		nResult = GetInitialK3(nPlasmaIndex) + (1 * t);
	} else {
		nResult = GetInitialL3(nPlasmaIndex) + (2 * t);
	}
	
	float fResult = float(nResult);
	fResult = mod(fResult, 4096.0);

	if (fResult < 0.0) {
		fResult += 4096.0;
	}

	return int(fResult);
}

int GetC4(int nXOffset0or1, int t)
{
	int nPlasmaIndex = GetPlasmaIndex(t);
	t = GetPerPlasmaTime(t);

	int nResult = 0;
	if (nXOffset0or1 == 0) {
		nResult = GetInitialK4(nPlasmaIndex) + (2 * t);
	} else {
		nResult = GetInitialL4(nPlasmaIndex) + (3 * t);
	}
	
	float fResult = float(nResult);
	fResult = mod(fResult, 4096.0);

	if (fResult < 0.0) {
		fResult += 4096.0;
	}

	return int(fResult);
}

float Palette0_GetRed(float nIndex)
{
	float a = 0.0;

	if ((nIndex >= 0.0) && (nIndex < 64.0)) {
		a = nIndex;
	} else if ((nIndex >= 64.0) && (nIndex < 128.0)) {
		a = 63.0 - (nIndex - 64.0);
	} else if ((nIndex >= 128.0) && (nIndex < 192.0)) {
		a = 0.0;
	} else {
		a = nIndex - 192.0;
	}

	return (cos(a*DPII/128.0+PI)*31.0+32.0) / 63.0;
}

float Palette0_GetGreen(float nIndex)
{
	return 0.0;
}

float Palette0_GetBlue(float nIndex)
{
	float a = 0.0;

	if ((nIndex >= 0.0) && (nIndex < 128.0)) {
		a = 0.0;
	} else if ((nIndex >= 128.0) && (nIndex < 192.0)) {
		a = nIndex - 128.0;
	} else {
		a = 63.0 - (nIndex - 192.0);
	}

	return (cos(a*DPII/128.0+PI)*31.0+32.0) / 63.0;
}

float Palette1_GetGreen(float nIndex)
{
	float a = 0.0;

	if ((nIndex >= 0.0) && (nIndex < 128.0)) {
		a = 0.0;
	} else if ((nIndex >= 128.0) && (nIndex < 192.0)) {
		a = nIndex - 128.0;
	} else {
		a = 63.0;
	}

	return (cos(a*DPII/128.0+PI)*31.0+32.0) / 63.0;
}

float Palette1_GetBlue(float nIndex)
{
	float a = 0.0;

	if ((nIndex >= 0.0) && (nIndex < 64.0)) {
		a = 0.0;
	} else if ((nIndex >= 64.0) && (nIndex < 128.0)) {
		a = nIndex - 64.0;
	} else if ((nIndex >= 128.0) && (nIndex < 192.0)) {
		a = 63.0 - (nIndex - 128.0);
	} else {
		a = nIndex - 192.0;
	}

	return (cos(a*DPII/128.0+PI)*31.0+32.0) / 63.0;
}

float Palette2_GetRed(float nIndex)
{
	float a = 0.0;

	if ((nIndex >= 0.0) && (nIndex < 64.0)) {
		a = 0.0;
	} else if ((nIndex >= 64.0) && (nIndex < 128.0)) {
		a = nIndex - 64.0;
	} else if ((nIndex >= 128.0) && (nIndex < 192.0)) {
		a = 63.0 - (nIndex - 128.0);
	} else {
		a = 0.0;
	}

	return (cos(a*DPII/128.0+PI)*31.0+32.0) / 63.0 / 2.0;
}

float Palette_GetRed(float nIndex, int t)
{
	int nPlasmaIndex = GetPlasmaIndex(t);
	t = GetPerPlasmaTime(t);
	float fResult = 0.0;

	if (nPlasmaIndex == 0) {
		fResult = Palette0_GetRed(nIndex);
	} else if (nPlasmaIndex == 1) {
		fResult = Palette0_GetRed(nIndex);
	} else if (nPlasmaIndex == 2) {
		fResult = Palette2_GetRed(nIndex);
	}

	return fResult;
}

float Palette_GetGreen(float nIndex, int t)
{
	int nPlasmaIndex = GetPlasmaIndex(t);
	t = GetPerPlasmaTime(t);
	float fResult = 0.0;

	if (nPlasmaIndex == 0) {
		fResult = Palette0_GetGreen(nIndex);
	} else if (nPlasmaIndex == 1) {
		fResult = Palette1_GetGreen(nIndex);
	} else if (nPlasmaIndex == 2) {
		fResult = Palette2_GetRed(nIndex);
	}

	return fResult;
}

float Palette_GetBlue(float nIndex, int t)
{
	int nPlasmaIndex = GetPlasmaIndex(t);
	t = GetPerPlasmaTime(t);
	float fResult = 0.0;

	if (nPlasmaIndex == 0) {
		fResult = Palette0_GetBlue(nIndex);
	} else if (nPlasmaIndex == 1) {
		fResult = Palette1_GetBlue(nIndex);
	} else if (nPlasmaIndex == 2) {
		fResult = Palette2_GetRed(nIndex);
	}

	return fResult;
}

void main(void)
{
	// t is the plasma's frame count (70 Hz).
	int t = int(iGlobalTime);

	// fPlasmaX is a float from 0 to 319,
	// fPlasmaY is a float from 0 to 399.
	float fPlasmaX = (gl_FragCoord.x / iResolution.x) * 319.0;
	float fPlasmaY = (gl_FragCoord.y / iResolution.y) * 399.0;
	fPlasmaY = 399.0 - fPlasmaY;

	fPlasmaY -= float(GetYOffset(t));
	/* fPlasmaX += float(GetXOffset(t)); */

	float fRed = 0.0;
	float fGreen = 0.0;
	float fBlue = 0.0;

	if ( (fPlasmaY >= 0.0) && (fPlasmaY < 280.0) ) {
		float fScreenX = gl_FragCoord.x;
		float fScreenY = gl_FragCoord.y;
		float ah = 0.0;
		float ccc = fPlasmaX / 4.0;
		float fOffset = 0.0;
		float bx = 0.0;

		int nXOffset0or1 = int(mod(fScreenX, 2.0));

		// On every odd row, toggle the x offset. This causes different
		// plasma constants to be read for these pixels, achieving a
		// chequered overlay of two plasmas.

		int xor = int(mod(fScreenY, 2.0));
		if (xor == 1) {
			if (nXOffset0or1 == 0) {
				nXOffset0or1 = 1;
			} else {
				nXOffset0or1 = 0;
			}
		}

		float c1 = float(GetC1(nXOffset0or1, t));
		float c2 = float(GetC2(nXOffset0or1, t));
		float c3 = float(GetC3(nXOffset0or1, t));
		float c4 = float(GetC4(nXOffset0or1, t));

		fOffset = ((fPlasmaY * 2.0) + (c2 * 2.0) - (ccc * 8.0) + (80.0 * 8.0)) / 2.0;
		bx = ((sin(fOffset*DPII/4096.0)*55.0+sin(fOffset*DPII/4096.0*4.0)*5.0+sin(fOffset*DPII/4096.0*17.0)*3.0+64.0)*16.0);

		fOffset = bx + c1 + (ccc * 8.0);
		ah = (sin(fOffset*DPII/4096.0)*55.0+sin(fOffset*DPII/4096.0*6.0)*5.0+sin(fOffset*DPII/4096.0*21.0)*4.0+64.0);

		fOffset = ((fPlasmaY * 2.0) + (c4 * 2.0) + (ccc * 32.0)) / 2.0;
		bx = ((sin(fOffset*DPII/4096.0)*55.0+sin(fOffset*DPII/4096.0*5.0)*8.0+sin(fOffset*DPII/4096.0*15.0)*2.0+64.0)*8.0);

		fOffset = bx + (fPlasmaY * 2.0) + c3 - (ccc * 4.0) + (80.0 * 4.0);
		ah += (sin(fOffset*DPII/4096.0)*55.0+sin(fOffset*DPII/4096.0*6.0)*5.0+sin(fOffset*DPII/4096.0*21.0)*4.0+64.0);

		fRed = Palette_GetRed(ah, t);
		fGreen = Palette_GetGreen(ah, t);
		fBlue = Palette_GetBlue(ah, t);
	}

	fRed = FadeColourComponent(fRed, t);
	fGreen = FadeColourComponent(fGreen, t);
	fBlue = FadeColourComponent(fBlue, t);

	gl_FragColor = vec4(fRed, fGreen, fBlue, 1.0);
}

