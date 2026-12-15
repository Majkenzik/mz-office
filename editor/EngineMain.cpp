#include <cstdio>
#include <cstdlib>

// All process-owned resources (documents, recovery leases, the LOK office,
// QML engine and application) must be scoped inside this call.
int runEditor(int argc, char **argv);

int main(int argc, char **argv)
{
    const int status = runEditor(argc, argv);
#if defined(__linux__) || defined(__APPLE__)
    // All editor, Qt and LibreOfficeKit instances have already been destroyed.
    // Avoid the remaining library globals in kit mode (LibreOffice 26.8):
    // Linux can hang in BufferedDecompositionFlusher, and macOS can crash in
    // SwAutoCorrect when its document outlives the shared item pools.
    // Preserve the real exit status, including failures from the test app.
    std::fflush(nullptr);
    std::_Exit(status);
#else
    return status;
#endif
}
