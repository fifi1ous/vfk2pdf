#ifndef VFK2JSON_EXPORT_H
#define VFK2JSON_EXPORT_H

// VFK2JSON_STATIC   – compiled straight into the program (Python module)
// VFK2JSON_BUILDING – building the shared library itself
#if defined(VFK2JSON_STATIC)
#  define VFK2JSON_EXPORT
#elif defined(_WIN32)
#  if defined(VFK2JSON_BUILDING)
#    define VFK2JSON_EXPORT __declspec(dllexport)
#  else
#    define VFK2JSON_EXPORT __declspec(dllimport)
#  endif
#else
#  define VFK2JSON_EXPORT __attribute__((visibility("default")))
#endif

#endif // VFK2JSON_EXPORT_H
