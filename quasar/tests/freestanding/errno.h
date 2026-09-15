/* Only for the Windows freestanding arithmetic test DLL.
 * Android/Linux builds use their own system errno.h. */
#define EINVAL 22
#define ERANGE 34
