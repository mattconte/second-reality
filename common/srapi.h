#ifndef U2_SRAPI_H_
#define U2_SRAPI_H_

/*
 * What the parts use of the shared code (common/, dis/): in second, the
 * parts are modules (DLLs on Windows) the demo loads, and they use the
 * program's copy (demo.c, SrPortPart in common/Jamfile). On Windows the
 * program has to export it (SR_API on functions, SR_DATA on variables) and
 * a part has to import its variables (SR_DATA); the shared code is built
 * with SR_CORE. Elsewhere the modules find what they use in the program
 * as they are, and these are nothing.
 *
 * A part run on its own, linked with the shared code, imports its
 * variables from itself on Windows; the linker allows that (warning 4217,
 * ignored in common/Jamfile).
 */
#ifdef _WIN32
#ifdef SR_CORE
#define SR_API	__declspec(dllexport)
#define SR_DATA	__declspec(dllexport)
#else
#define SR_API
#define SR_DATA	__declspec(dllimport)
#endif
#else
#define SR_API
#define SR_DATA
#endif

#endif
