#include <cstdio>
#include <cstdlib>

// All process-owned resources (documents, recovery leases, the LOK office,
// QML engine and application) must be scoped inside this call.
int runEditor(int argc, char **argv);

int main(int argc, char **argv)
{
    const int status = runEditor(argc, argv);
#ifdef __linux__
    // In kit mode LibreOffice 26.8 skips DeInitVCL. After rendering graphics
    // its BufferedDecompositionFlusher may still be waiting on a condition
    // variable when the library's static destructors try to destroy it.
    // The isolated Linux editor has already unwound all its own objects.
    std::fflush(nullptr);
    std::_Exit(status);
#else
    return status;
#endif
}
