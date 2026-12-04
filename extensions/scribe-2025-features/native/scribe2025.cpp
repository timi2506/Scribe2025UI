// Native kppmods module to unlock 2025 Kindle Scribe (3rd Gen / "GPC") features
// on the 2022/2024 Kindle Scribe (Cloud Drive: Google Drive / OneDrive / OneNote / Outlook,
// Add to Workspace, Carafe Navigation, GPC Template Picker, Scribe AI, Notebook Insights,
// and Send/Share to Alexa), gated by saved extension settings.

#include <kppmods/kppmods.h>
#include <stddef.h>
#include <stdint.h>

#ifdef SCRIBE2025_STANDALONE

using Elf32_Word = uint32_t;
using Elf32_Addr = uint32_t;
using Elf32_Off = uint32_t;
using Elf32_Half = uint16_t;

struct Elf32_Phdr {
    Elf32_Word p_type;
    Elf32_Off p_offset;
    Elf32_Addr p_vaddr;
    Elf32_Addr p_paddr;
    Elf32_Word p_filesz;
    Elf32_Word p_memsz;
    Elf32_Word p_flags;
    Elf32_Word p_align;
};

struct dl_phdr_info {
    Elf32_Addr dlpi_addr;
    const char *dlpi_name;
    const Elf32_Phdr *dlpi_phdr;
    Elf32_Half dlpi_phnum;
};

static constexpr Elf32_Word PT_LOAD = 1;
static constexpr Elf32_Word PF_X = 1;
static constexpr Elf32_Word PF_R = 4;

#define RTLD_NEXT (reinterpret_cast<void *>(-1))

static constexpr int O_RDONLY = 0;
static constexpr int O_WRONLY = 1;
static constexpr int O_CREAT = 0x40;

static constexpr int PROT_READ = 1;
static constexpr int PROT_WRITE = 2;
static constexpr int PROT_EXEC = 4;

static constexpr int _SC_PAGESIZE = 30;
static constexpr int LOG_INFO = 6;

struct LIPC;
using LIPCcode = int;
static constexpr LIPCcode LIPC_OK = 0;
static constexpr LIPCcode LIPC_ERROR_INTERNAL = 1;

extern "C" {
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
size_t strlen(const char *s);
const char *strstr(const char *haystack, const char *needle);
const char *strrchr(const char *s, int c);
char *strdup(const char *s);
void *memcpy(void *dst, const void *src, size_t n);
int snprintf(char *str, size_t size, const char *format, ...);
int open(const char *pathname, int flags, ...);
long read(int fd, void *buf, size_t count);
int close(int fd);
long readlink(const char *pathname, char *buf, size_t bufsiz);
int mkdir(const char *pathname, unsigned int mode);
int unlink(const char *pathname);
long sysconf(int name);
int mprotect(void *addr, size_t len, int prot);
void *dlsym(void *handle, const char *symbol);
int dl_iterate_phdr(int (*callback)(struct dl_phdr_info *, size_t, void *), void *data);
}

#else

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <link.h>
#include <openlipc.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <syslog.h>
#include <unistd.h>

#endif

namespace {

bool g_masterEnabled = true;
bool g_cloudDrive = true;
bool g_scribeAI = true;
bool g_carafeUI = true;
bool g_alexaShare = true;
bool g_activeCanvas = true;
bool g_pdfBlankPageFixes = true;
bool g_stylusShapes = true;
bool g_cogniSearch = true;
bool g_kftMenu = false;
bool g_notebookTabRearch = true;
bool g_libraryRearchIgnite = true;
bool g_workspaceFastSync = false;
bool g_libraryFastSync = false;
bool g_is5203 = false;

bool inKpp() {
    static int cached = -1;
    if (cached >= 0) {
        return cached != 0;
    }
    char executable[1024];
    const auto n = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
    if (n < 0) {
        cached = 0;
        return false;
    }
    executable[n] = 0;
    const auto *name = strrchr(executable, '/');
    cached = (name && (!strcmp(name + 1, "KPPMainAppV2") ||
                       !strcmp(name + 1, "KPPMainApp")))
                 ? 1
                 : 0;
    return cached != 0;
}

bool readFileSmall(const char *path, char *buf, size_t cap) {
    if (!path || !buf || cap < 2) {
        return false;
    }
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return false;
    }
    size_t total = 0;
    while (total < cap - 1) {
        const auto n = read(fd, buf + total, cap - 1 - total);
        if (n <= 0) {
            break;
        }
        total += static_cast<size_t>(n);
    }
    close(fd);
    buf[total] = '\0';
    return total > 0;
}

bool isWhitespace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool parseJsonBool(const char *json, const char *key, bool defaultVal) {
    if (!json || !key) {
        return defaultVal;
    }
    char pattern[96];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    const char *p = strstr(json, pattern);
    if (!p) {
        return defaultVal;
    }
    p += strlen(pattern);
    while (*p && isWhitespace(*p)) {
        ++p;
    }
    if (*p != ':') {
        return defaultVal;
    }
    ++p;
    while (*p && isWhitespace(*p)) {
        ++p;
    }
    if (!strncmp(p, "true", 4)) {
        return true;
    }
    if (!strncmp(p, "false", 5)) {
        return false;
    }
    return defaultVal;
}

void ensureFlagFile(const char *path) {
    int fd = open(path, O_CREAT | O_WRONLY, 0644);
    if (fd >= 0) {
        close(fd);
    }
}

void syncToggleGroup(const char *const *names, size_t count, bool enabled) {
    char path[256];
    for (size_t i = 0; i < count; ++i) {
        snprintf(path, sizeof(path), "/var/local/kft/field_test_toggles/%s", names[i]);
        if (enabled) {
            ensureFlagFile(path);
        } else {
            unlink(path);
        }
    }
}

void syncKftFeatureToggles() {
    mkdir("/var/local/kft", 0755);
    mkdir("/var/local/kft/field_test_toggles", 0755);

    static constexpr const char *kCloudDrive[] = {
        "ThirdPartyCloudDriveIntegrationEnable",
        "AddToWorkspace",
        "FavoritesInWorkspace",
        "OneDriveFilter",
        "CloudDriveWorkspaceIngress",
        "CLOUDDRIVE_BP_DEVICE",
        "ADDTOWORKSPACE_BP",
        "WorkspaceSuggestedFilters",
        "AssetPickerSearch",
    };
    static constexpr const char *kScribeAI[] = {
        "KPPReaderStandaloneNotebook",
        "ScribeAIWritingBW",
        "RealtimeRefine",
    };
    static constexpr const char *kCarafeUI[] = {
        "BrowseByWidget",
        "AnnotationNotebookS",
        "StandaloneNotebookPageManagement",
        "HomeLaunchpad",
        "PDOC_THUMBNAILS",
        "UCM-QN",
        "GPCNotebookTemplatePicker",
        "LibraryGenres",
        "KPPChrome",
        "CarafeNavigation",
        "UxRefreshNavigation",
        "UxRefreshTaskSwitcher",
        "SystemGestureSwipeUp",
        "OpenDictionaryFromInfocard",
        "FontSizeLargeTiersScribe",
        "LinkPreviewSnippet",
        "CreateNotebookV2",
    };
    static constexpr const char *kActiveCanvas[] = {
        "OnImageWriting",
        "YJOPHandwrittenStickyNotes",
        "YjopStructuredAnnotations",
        "YjopMarginExpansion",
        "YjopSmartZoom",
    };
    static constexpr const char *kMultiModalYjop[] = {
        "MultiModalYJOP",
    };
    static constexpr const char *kStylusShapes[] = {
        "Outlines",
        "PremiumStylusShape",
        "NotebookToolbarAutoRefineShapeToggle",
        "CloudShapes",
        "StandaloneNotebookPageColorSetting",
        "LassoCabV2",
        "NotebookLineAngleGuides",
        "NotebookNewShapes",
    };
    static constexpr const char *kCogniSearch[] = {
        "PinnableContent",
        "NativeStoreSearch",
        "CogniSearch",
        "LibraryIndexerSearch",
        "LibraryIndexerData",
        "SherpaInBookSearch",
        "HwrSearchBackport",
    };
    static constexpr const char *kAlexaShare[] = {
        "SendToAlexaPdocs",
        "SendToAlexaStandAloneNotebooks",
        "ShareWithAlexa",
        "SendToAssistantPdocs",
        "SendToAssistantStandaloneNotebooks",
        "ShareWithAssistant",
    };
    static constexpr const char *kNotebookTabRearch[] = {
        "NotebookTabRearchitecture",
    };
    static constexpr const char *kLibraryRearchIgnite[] = {
        "LibraryRearchitecture",
    };
    static constexpr const char *kWorkspaceFastSync[] = {
        "WorkspaceMigrationToFastSync",
    };
    static constexpr const char *kLibraryFastSync[] = {
        "LibraryFastSyncEreader",
    };

    syncToggleGroup(kCloudDrive, sizeof(kCloudDrive) / sizeof(kCloudDrive[0]),
                    g_masterEnabled && g_cloudDrive);
    syncToggleGroup(kScribeAI, sizeof(kScribeAI) / sizeof(kScribeAI[0]),
                    g_masterEnabled && g_scribeAI);
    syncToggleGroup(kCarafeUI, sizeof(kCarafeUI) / sizeof(kCarafeUI[0]),
                    g_masterEnabled && g_carafeUI);
    syncToggleGroup(kActiveCanvas, sizeof(kActiveCanvas) / sizeof(kActiveCanvas[0]),
                    g_masterEnabled && g_activeCanvas);
    syncToggleGroup(kMultiModalYjop, sizeof(kMultiModalYjop) / sizeof(kMultiModalYjop[0]),
                    g_masterEnabled && g_activeCanvas && !g_pdfBlankPageFixes);
    syncToggleGroup(kStylusShapes, sizeof(kStylusShapes) / sizeof(kStylusShapes[0]),
                    g_masterEnabled && g_stylusShapes);
    syncToggleGroup(kCogniSearch, sizeof(kCogniSearch) / sizeof(kCogniSearch[0]),
                    g_masterEnabled && g_cogniSearch);
    syncToggleGroup(kAlexaShare, sizeof(kAlexaShare) / sizeof(kAlexaShare[0]),
                    g_masterEnabled && g_alexaShare);
    syncToggleGroup(kNotebookTabRearch, sizeof(kNotebookTabRearch) / sizeof(kNotebookTabRearch[0]),
                    g_masterEnabled && g_notebookTabRearch);
    syncToggleGroup(kLibraryRearchIgnite, sizeof(kLibraryRearchIgnite) / sizeof(kLibraryRearchIgnite[0]),
                    g_masterEnabled && g_libraryRearchIgnite);
    syncToggleGroup(kWorkspaceFastSync, sizeof(kWorkspaceFastSync) / sizeof(kWorkspaceFastSync[0]),
                    g_masterEnabled && g_workspaceFastSync);
    syncToggleGroup(kLibraryFastSync, sizeof(kLibraryFastSync) / sizeof(kLibraryFastSync[0]),
                    g_masterEnabled && g_libraryFastSync);

    if (g_masterEnabled && g_carafeUI) {
        ensureFlagFile("/var/local/ENABLE_CARAFE");
        ensureFlagFile("/var/local/ENABLE_KPP_CHROME");
        ensureFlagFile("/var/local/ENABLE_LIBRARY_GENRES");
        ensureFlagFile("/var/local/ENABLE_UX_REFRESH");
    } else {
        unlink("/var/local/ENABLE_CARAFE");
        unlink("/var/local/ENABLE_KPP_CHROME");
        unlink("/var/local/ENABLE_LIBRARY_GENRES");
        unlink("/var/local/ENABLE_UX_REFRESH");
    }
    if (g_masterEnabled && g_libraryRearchIgnite) {
        ensureFlagFile("/var/local/LIBRARY_REARCH_READY");
    } else {
        unlink("/var/local/LIBRARY_REARCH_READY");
    }
}

void detectFirmware() {
    char buf[128];
    if (readFileSmall("/etc/prettyversion.txt", buf, sizeof(buf))) {
        g_is5203 = (strstr(buf, "5.20.3") != nullptr);
    }
}

void loadSettings(const kppmod_context_v2 *context) {
    char json[4096];
    bool loaded = false;

    if (context && context->config) {
        const char *slash = strrchr(context->config, '/');
        if (slash && slash > context->config) {
            const auto dirLen = static_cast<size_t>(slash - context->config);
            if (dirLen < 464) {
                char path[512];
                memcpy(path, context->config, dirLen);
                snprintf(path + dirLen, sizeof(path) - dirLen, "/data/scribe-2025-features.json");
                loaded = readFileSmall(path, json, sizeof(json));
            }
        }
    }
    if (!loaded) {
        loaded = readFileSmall("/mnt/us/.eink-sdk/var/lib/kppmods/data/scribe-2025-features.json",
                               json, sizeof(json));
    }
    if (!loaded) {
        loaded = readFileSmall("/var/local/kppmods/data/scribe-2025-features.json",
                               json, sizeof(json));
    }
    if (!loaded) {
        return;
    }

    g_masterEnabled = parseJsonBool(json, "enabled", true);
    g_cloudDrive = parseJsonBool(json, "cloudDrive", true);
    g_scribeAI = parseJsonBool(json, "scribeAI", true);
    g_carafeUI = parseJsonBool(json, "carafeUI", true);
    g_alexaShare = parseJsonBool(json, "alexaShare", true);
    g_activeCanvas = parseJsonBool(json, "activeCanvas", true);
    g_pdfBlankPageFixes = parseJsonBool(json, "pdfBlankPageFixes", true);
    g_stylusShapes = parseJsonBool(json, "stylusShapes", true);
    g_cogniSearch = parseJsonBool(json, "cogniSearch", true);
    g_kftMenu = parseJsonBool(json, "kftMenu", false);
    g_notebookTabRearch = parseJsonBool(json, "notebookTabRearch", true);
    g_libraryRearchIgnite = parseJsonBool(json, "libraryRearchIgnite", true);
    g_workspaceFastSync = parseJsonBool(json, "workspaceFastSync", false);
    g_libraryFastSync = parseJsonBool(json, "libraryFastSync", false);
}

bool shouldForceEnableFeature(int featureId) {
    if (!g_masterEnabled) {
        return false;
    }
    if (g_is5203) {
        switch (featureId) {
        case 0x0b: // NotebookTabRearchitecture
            return g_notebookTabRearch;
        case 0x0f: // KPPReaderStandaloneNotebook
        case 0x52: // ScribeAIWritingBW
        case 0x86: // RealtimeRefine
            return g_scribeAI;
        case 0x11: // ThirdPartyCloudDriveIntegrationEnable
        case 0x21: // AddToWorkspace
        case 0x28: // FavoritesInWorkspace
        case 0x5e: // OneDriveFilter
        case 0x64: // CloudDriveWorkspaceIngress
        case 0x76: // CLOUDDRIVE_BP_DEVICE
        case 0x77: // ADDTOWORKSPACE_BP
        case 0x84: // WorkspaceSuggestedFilters
        case 0x9a: // AssetPickerSearch
            return g_cloudDrive;
        case 0x16: // BrowseByWidget
        case 0x1d: // AnnotationNotebookS
        case 0x1e: // StandaloneNotebookPageManagement
        case 0x27: // HomeLaunchpad
        case 0x30: // PDOC_THUMBNAILS
        case 0x34: // UCM-QN
        case 0x3c: // GPCNotebookTemplatePicker
        case 0x62: // KPPChrome
        case 0x66: // UxRefreshNavigation
        case 0x7a: // SystemGestureSwipeUp
        case 0x83: // OpenDictionaryFromInfocard
        case 0x87: // CreateNotebookV2
        case 0x8e: // FontSizeLargeTiersScribe
        case 0x9f: // UxRefreshTaskSwitcher
        case 0xa3: // LinkPreviewSnippet
            return g_carafeUI;
        case 0x20: // Outlines
        case 0x2a: // PremiumStylusShape
        case 0x2b: // NotebookToolbarAutoRefineShapeToggle
        case 0x42: // CloudShapes
        case 0x5c: // StandaloneNotebookPageColorSetting
        case 0x63: // LassoCabV2
        case 0x8b: // NotebookLineAngleGuides
        case 0x92: // NotebookNewShapes
            return g_stylusShapes;
        case 0x22: // OnImageWriting
        case 0x74: // YJOPHandwrittenStickyNotes
        case 0x8d: // YjopStructuredAnnotations
        case 0x8f: // YjopMarginExpansion
        case 0x90: // YjopBlankPage
        case 0xa8: // YjopSmartZoom
            return g_activeCanvas;
        case 0x8a: // MultiModalYJOP
            return g_activeCanvas && !g_pdfBlankPageFixes;
        case 0x3a: // PinnableContent
        case 0x69: // HwrSearchBackport
        case 0x6a: // NativeStoreSearch
        case 0x6b: // CogniSearch
        case 0x6c: // LibraryIndexerSearch
        case 0x6d: // LibraryIndexerData
        case 0x79: // SherpaInBookSearch
            return g_cogniSearch;
        case 0x48: // LibraryRearchitecture
            return g_libraryRearchIgnite;
        case 0x4a: // WorkspaceMigrationToFastSync
            return g_workspaceFastSync;
        case 0x4c: // LibraryFastSyncEreader
            return g_libraryFastSync;
        case 0x5a: // SendToAssistantPdocs
        case 0x5b: // SendToAssistantStandaloneNotebooks
        case 0x9d: // ShareWithAssistant
            return g_alexaShare;
        default:
            return false;
        }
    }
    switch (featureId) {
    case 0x0b: // NotebookTabRearchitecture
        return g_notebookTabRearch;
    case 0x0f: // KPPReaderStandaloneNotebook
    case 0x52: // ScribeAIWritingBW
        return g_scribeAI;
    case 0x11: // ThirdPartyCloudDriveIntegrationEnable
    case 0x21: // AddToWorkspace
    case 0x29: // FavoritesInWorkspace
    case 0x5e: // OneDriveFilter
    case 0x64: // CloudDriveWorkspaceIngress
    case 0x67: // KindlePlanner
    case 0x70: // ShadowDrive
    case 0x71: // CLOUDDRIVE_BP_DEVICE
    case 0x72: // ADDTOWORKSPACE_BP
    case 0x82: // WorkspaceSuggestedFilters
    case 0x94: // AssetPickerSearch
        return g_cloudDrive;
    case 0x16: // BrowseByWidget
    case 0x1d: // AnnotationNotebookS
    case 0x1e: // StandaloneNotebookPageManagement
    case 0x28: // HomeLaunchpad
    case 0x31: // PDOC_THUMBNAILS
    case 0x35: // UCM-QN
    case 0x3d: // GPCNotebookTemplatePicker
    case 0x4e: // LibraryGenres
    case 0x62: // KPPChrome
    case 0x66: // CarafeNavigation
    case 0x85: // CreateNotebookV2
        return g_carafeUI;
    case 0x20: // Outlines
    case 0x2b: // PremiumStylusShape
    case 0x2c: // NotebookToolbarAutoRefineShapeToggle
    case 0x43: // CloudShapes
    case 0x5c: // StandaloneNotebookPageColorSetting
    case 0x63: // LassoCabV2
    case 0x88: // NotebookLineAngleGuides
    case 0x8f: // NotebookNewShapes
        return g_stylusShapes;
    case 0x22: // OnImageWriting
    case 0x6f: // YJOPHandwrittenStickyNotes
    case 0x8a: // YjopStructuredAnnotations
    case 0x8c: // YjopMarginExpansion
    case 0x8d: // YjopBlankPage
        return g_activeCanvas;
    case 0x87: // MultiModalYJOP
        return g_activeCanvas && !g_pdfBlankPageFixes;
    case 0x3b: // PinnableContent
    case 0x69: // NativeStoreSearch
    case 0x6a: // CogniSearch
    case 0x6b: // LibraryIndexerSearch
    case 0x6c: // LibraryIndexerData
    case 0x74: // SherpaInBookSearch
        return g_cogniSearch;
    case 0x49: // LibraryRearchitecture
        return g_libraryRearchIgnite;
    case 0x4b: // WorkspaceMigrationToFastSync
        return g_workspaceFastSync;
    case 0x4d: // LibraryFastSyncEreader
        return g_libraryFastSync;
    case 0x5a: // SendToAlexaPdocs
    case 0x5b: // SendToAlexaStandAloneNotebooks
    case 0x97: // ShareWithAlexa
        return g_alexaShare;
    default:
        return false;
    }
}

unsigned char *findBytes(unsigned char *begin, unsigned char *end,
                         const uint8_t *sig, size_t sigLen) {
    if (sigLen == 0 || static_cast<size_t>(end - begin) < sigLen) {
        return end;
    }
    const auto *limit = end - sigLen;
    for (auto *p = begin; p <= limit; ++p) {
        if (*p != sig[0]) {
            continue;
        }
        size_t i = 1;
        while (i < sigLen && p[i] == sig[i]) {
            ++i;
        }
        if (i == sigLen) {
            return p;
        }
    }
    return end;
}

// Locate FeatureChecker's internal IsGPCOrOG helper (0x028cf27c in 5.20.2) by its
// unique 26-byte Thumb-2 instruction sequence and patch it to return true (1),
// so FeatureConfig initializes all GPC features with default "enabled".
struct GpcHelperGate {
    unsigned char *address = nullptr;
    unsigned matches = 0;
};

int findGpcHelper(dl_phdr_info *image, size_t, void *opaque) {
    if (image->dlpi_name && *image->dlpi_name) {
        return 0;
    }
    auto &gate = *static_cast<GpcHelperGate *>(opaque);
    static constexpr uint8_t kSig[] = {
        0x03, 0x68, 0x5b, 0x6c, 0x98, 0x47, 0x04, 0x46, 0x00, 0x98,
        0x03, 0x68, 0xdb, 0x6c, 0x98, 0x47, 0x14, 0x3c, 0x01, 0x2c,
        0x8c, 0xbf, 0x04, 0x46, 0x01, 0x24
    };
    for (unsigned i = 0; i < image->dlpi_phnum; ++i) {
        const auto &p = image->dlpi_phdr[i];
        if (p.p_type != PT_LOAD || (p.p_flags & (PF_R | PF_X)) != (PF_R | PF_X)) {
            continue;
        }
        auto *begin = reinterpret_cast<unsigned char *>(image->dlpi_addr + p.p_vaddr);
        auto *end = begin + p.p_memsz;
        auto *it = begin;
        while ((it = findBytes(it, end, kSig, sizeof(kSig))) != end) {
            if (it - begin >= 0x2e) {
                auto *fnStart = it - 0x2e;
                uint16_t pushInsn = 0;
                memcpy(&pushInsn, fnStart, 2);
                if (pushInsn == 0xb537) { // push {r0, r1, r2, r4, r5, lr}
                    gate.address = fnStart;
                    ++gate.matches;
                }
            }
            it += 2;
        }
    }
    return 1;
}

int patchGpcHelper(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    GpcHelperGate gate;
    dl_iterate_phdr(findGpcHelper, &gate);
    if (gate.matches != 1 || !gate.address) {
        return 0;
    }
    if (api->claim_hook(context, "scribe2025.featurechecker.gpc_helper", gate.address)) {
        return 16;
    }
    const auto pageSize = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    const auto page = reinterpret_cast<uintptr_t>(gate.address) & ~(pageSize - 1);
    const auto end = (reinterpret_cast<uintptr_t>(gate.address) + 4 + pageSize - 1) &
                     ~(pageSize - 1);
    if (mprotect(reinterpret_cast<void *>(page), end - page,
                 PROT_READ | PROT_WRITE | PROT_EXEC)) {
        return 13;
    }
    constexpr uint16_t retTrue[] = {0x2001, 0x4770}; // movs r0, #1; bx lr
    memcpy(gate.address, retTrue, sizeof(retTrue));
    __builtin___clear_cache(reinterpret_cast<char *>(gate.address),
                            reinterpret_cast<char *>(gate.address + 4));
    mprotect(reinterpret_cast<void *>(page), end - page, PROT_READ | PROT_EXEC);
    api->log(context, LOG_INFO, "Patched FeatureChecker GPC helper to return true");
    return 0;
}

// Locate FieldTestService's FieldTestManager constructor call (0x028d167c in 5.20.2)
// where `movs r3, #0x0` passes `isKFTEnabled = false`, and patch it to `movs r3, #0x1`
// so FieldTestManager enables KFT, enrolls the device, and honors all files in
// /var/local/kft/field_test_toggles/<FeatureName> inside FeatureChecker::isFeatureEnabled.
struct KftEnableGate {
    unsigned char *address = nullptr;
    unsigned matches = 0;
};

int findKftEnable(dl_phdr_info *image, size_t, void *opaque) {
    if (image->dlpi_name && *image->dlpi_name) {
        return 0;
    }
    auto &gate = *static_cast<KftEnableGate *>(opaque);
    static constexpr uint8_t kSig[] = {
        0x00, 0x23, 0x54, 0x20, 0x04, 0x96, 0x0d, 0xf1, 0x10, 0x08,
        0x03, 0xae, 0x0d, 0xf1, 0x08, 0x09, 0x01, 0x93, 0xcd, 0xe9,
        0x02, 0x35
    };
    for (unsigned i = 0; i < image->dlpi_phnum; ++i) {
        const auto &p = image->dlpi_phdr[i];
        if (p.p_type != PT_LOAD || (p.p_flags & (PF_R | PF_X)) != (PF_R | PF_X)) {
            continue;
        }
        auto *begin = reinterpret_cast<unsigned char *>(image->dlpi_addr + p.p_vaddr);
        auto *end = begin + p.p_memsz;
        auto *it = begin;
        while ((it = findBytes(it, end, kSig, sizeof(kSig))) != end) {
            if (it + 0x22 <= end) {
                auto *movR3 = it + 0x1a;
                uint16_t insn = 0;
                memcpy(&insn, movR3, 2);
                if (insn == 0x2300) { // movs r3, #0x0
                    gate.address = movR3;
                    ++gate.matches;
                }
            }
            it += 2;
        }
    }
    return 1;
}

int patchKftEnable(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    KftEnableGate gate;
    dl_iterate_phdr(findKftEnable, &gate);
    if (gate.matches != 1 || !gate.address) {
        return 0;
    }
    if (api->claim_hook(context, "scribe2025.featurechecker.kft_enable", gate.address)) {
        return 16;
    }
    const auto pageSize = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    const auto page = reinterpret_cast<uintptr_t>(gate.address) & ~(pageSize - 1);
    const auto end = (reinterpret_cast<uintptr_t>(gate.address) + 2 + pageSize - 1) &
                     ~(pageSize - 1);
    if (mprotect(reinterpret_cast<void *>(page), end - page,
                 PROT_READ | PROT_WRITE | PROT_EXEC)) {
        return 13;
    }
    constexpr uint16_t movR3True = 0x2301; // movs r3, #0x1
    memcpy(gate.address, &movR3True, sizeof(movR3True));
    __builtin___clear_cache(reinterpret_cast<char *>(gate.address),
                            reinterpret_cast<char *>(gate.address + 2));
    mprotect(reinterpret_cast<void *>(page), end - page, PROT_READ | PROT_EXEC);
    api->log(context, LOG_INFO, "Patched FieldTestService to enable KFT file toggles");
    return 0;
}

struct ExactSigGate {
    const uint8_t *sig = nullptr;
    size_t sigLen = 0;
    size_t patchOffset = 0;
    unsigned char *address = nullptr;
    unsigned matches = 0;
};

int findExactSig(dl_phdr_info *image, size_t, void *opaque) {
    if (image->dlpi_name && *image->dlpi_name) {
        return 0;
    }
    auto &gate = *static_cast<ExactSigGate *>(opaque);
    for (unsigned i = 0; i < image->dlpi_phnum; ++i) {
        const auto &p = image->dlpi_phdr[i];
        if (p.p_type != PT_LOAD || (p.p_flags & (PF_R | PF_X)) != (PF_R | PF_X)) {
            continue;
        }
        auto *begin = reinterpret_cast<unsigned char *>(image->dlpi_addr + p.p_vaddr);
        auto *end = begin + p.p_memsz;
        auto *it = begin;
        while ((it = findBytes(it, end, gate.sig, gate.sigLen)) != end) {
            gate.address = it + gate.patchOffset;
            ++gate.matches;
            it += 2;
        }
    }
    return 1;
}

int patchThumbBytes(const kppmod_api_v2 *api, const kppmod_context_v2 *context,
                    const char *claimName, const uint8_t *sig, size_t sigLen,
                    size_t patchOffset, const void *patchData, size_t patchLen,
                    const char *logMsg, bool *didPatch = nullptr) {
    if (didPatch) {
        *didPatch = false;
    }
    ExactSigGate gate;
    gate.sig = sig;
    gate.sigLen = sigLen;
    gate.patchOffset = patchOffset;
    dl_iterate_phdr(findExactSig, &gate);
    if (gate.matches != 1 || !gate.address) {
        return 0;
    }
    if (api->claim_hook(context, claimName, gate.address)) {
        return 16;
    }
    const auto pageSize = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    const auto page = reinterpret_cast<uintptr_t>(gate.address) & ~(pageSize - 1);
    const auto end = (reinterpret_cast<uintptr_t>(gate.address) + patchLen + pageSize - 1) &
                     ~(pageSize - 1);
    if (mprotect(reinterpret_cast<void *>(page), end - page,
                 PROT_READ | PROT_WRITE | PROT_EXEC)) {
        return 13;
    }
    memcpy(gate.address, patchData, patchLen);
    __builtin___clear_cache(reinterpret_cast<char *>(gate.address),
                            reinterpret_cast<char *>(gate.address + patchLen));
    mprotect(reinterpret_cast<void *>(page), end - page, PROT_READ | PROT_EXEC);
    api->log(context, LOG_INFO, logMsg);
    if (didPatch) {
        *didPatch = true;
    }
    return 0;
}

// Patch FeatureConfig's Feature 0x0b (NotebookTabRearchitecture) gate (0x028d2866 in 5.20.2,
// 0x0287abca in 5.20.3) where `cbnz r0, ...` skips `"enabled"` on 2022/2024 Scribe, to `b ...` (`"enabled"`).
int patchNotebookTabRearch(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    static constexpr uint8_t kSig[] = {
        0x0a, 0x23, 0xc6, 0xf8, 0x14, 0x32, 0xff, 0xf7, 0x95, 0xfc, 0xfc, 0xf7,
        0x9f, 0xfe, 0x10, 0xb9, 0xfc, 0xf7, 0xa5, 0xfe, 0x58, 0xb9, 0xdf, 0xf8
    };
    constexpr uint16_t bEnabled = 0xe00e; // b 0x28d2886 ("enabled")
    bool matched = false;
    const int r = patchThumbBytes(api, context, "scribe2025.notebooks.tab_rearchitecture",
                                  kSig, sizeof(kSig), 14, &bEnabled, sizeof(bEnabled),
                                  "Patched FeatureConfig NotebookTabRearchitecture (0x0b) to enabled",
                                  &matched);
    if (matched) {
        return r;
    }
    static constexpr uint8_t kSig5203[] = {
        0xff, 0xf7, 0x83, 0xfc, 0xfc, 0xf7, 0x1d, 0xfd, 0x10, 0xb9, 0xfc, 0xf7,
        0x23, 0xfd, 0x58, 0xb9, 0xdf, 0xf8, 0xdc, 0x19, 0x79, 0x44, 0x0d, 0xf5
    };
    return patchThumbBytes(api, context, "scribe2025.notebooks.tab_rearchitecture",
                           kSig5203, sizeof(kSig5203), 8, &bEnabled, sizeof(bEnabled),
                           "Patched FeatureConfig NotebookTabRearchitecture (0x0b) to enabled");
}

// Patch FeatureConfig's LibraryRearchitecture gate (0x49 @ 0x028d3bfc in 5.20.2,
// 0x48 @ 0x0287bf76 in 5.20.3) where `cbnz r0, ...` skips `"enabled"` unless GPC/OG, to `b ...` (`"enabled"`).
int patchLibraryRearch(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    static constexpr uint8_t kSig[] = {
        0xfe, 0xf7, 0xca, 0xfa, 0xfb, 0xf7, 0x02, 0xfb, 0x90, 0xb9, 0xfb, 0xf7,
        0x3d, 0xfb, 0x98, 0xb9, 0xfb, 0xf7, 0xea, 0xfc, 0xa0, 0xb9, 0xfb, 0xf7
    };
    constexpr uint16_t bEnabled = 0xe012; // b 0x28d3c24 ("enabled")
    bool matched = false;
    const int r = patchThumbBytes(api, context, "scribe2025.library.rearchitecture",
                                  kSig, sizeof(kSig), 8, &bEnabled, sizeof(bEnabled),
                                  "Patched FeatureConfig LibraryRearchitecture (0x49) to enabled",
                                  &matched);
    if (matched) {
        return r;
    }
    static constexpr uint8_t kSig5203[] = {
        0xc3, 0xf8, 0xf8, 0x27, 0xfe, 0xf7, 0xad, 0xfa, 0xfb, 0xf7, 0x29, 0xf9,
        0xa8, 0xb9, 0xfb, 0xf7, 0x64, 0xf9, 0xb0, 0xb9, 0xfb, 0xf7, 0x5d, 0xfb
    };
    constexpr uint16_t bEnabled5203 = 0xe015; // b 0x287bfa4 ("enabled")
    return patchThumbBytes(api, context, "scribe2025.library.rearchitecture",
                           kSig5203, sizeof(kSig5203), 12, &bEnabled5203, sizeof(bEnabled5203),
                           "Patched FeatureConfig LibraryRearchitecture (0x48) to enabled");
}

// Patch NotetakingFeatureManager::isBlankPageEnabled() (0x017b3ea0 in 5.20.2, 0x018a5240 in 5.20.3)
// to return bookFormatIsYJOP() directly, bypassing Feature 0x8d (5.20.2) / 0x90 (5.20.3),
// and patch KUXToolbar::KUXToolbar() (0x01a63e8a in 5.20.2, 0x01b7cd6a in 5.20.3) so template 5
// receives true for Blank Page when building the toolbar options.
int patchPdfBlankPage(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    static constexpr uint8_t kSig[] = {
        0x10, 0xb5, 0x04, 0x46, 0xff, 0xf7, 0xa5, 0xff,
        0x30, 0xb1, 0x8d, 0x21, 0x60, 0x69, 0xbd, 0xe8,
        0x10, 0x40, 0x03, 0x68, 0x9b, 0x68, 0x18, 0x47,
        0x10, 0xbd
    };
    constexpr uint16_t popR4Pc = 0xbd10; // return bookFormatIsYJOP() directly
    bool matched1 = false;
    int r1 = patchThumbBytes(api, context, "scribe2025.yjop.blank_page",
                             kSig, sizeof(kSig), 8, &popR4Pc, sizeof(popR4Pc),
                             "Patched NotetakingFeatureManager::isBlankPageEnabled for YJOP PDFs",
                             &matched1);
    if (!matched1) {
        static constexpr uint8_t kSig5203[] = {
            0x10, 0xb5, 0x04, 0x46, 0xff, 0xf7, 0xac, 0xff,
            0x30, 0xb1, 0x90, 0x21, 0x60, 0x69, 0xbd, 0xe8,
            0x10, 0x40, 0x03, 0x68, 0x9b, 0x68, 0x18, 0x47,
            0x10, 0xbd
        };
        r1 = patchThumbBytes(api, context, "scribe2025.yjop.blank_page",
                             kSig5203, sizeof(kSig5203), 8, &popR4Pc, sizeof(popR4Pc),
                             "Patched NotetakingFeatureManager::isBlankPageEnabled for YJOP PDFs");
    }

    static constexpr uint8_t kToolbarSig[] = {
        0x28, 0x46, 0x6b, 0xf2, 0xa5, 0xd4, 0x8d, 0x21,
        0x28, 0x46, 0x6b, 0xf2, 0x79, 0xd4, 0x8d, 0xf8,
        0x3b, 0x00, 0x28, 0x46, 0x6b, 0xf2, 0x7e, 0xd4
    };
    constexpr uint16_t retTrueToolbar[] = {0x2001, 0xbf00}; // movs r0, #1; nop
    bool matched2 = false;
    int r2 = patchThumbBytes(api, context, "scribe2025.yjop.blank_page_toolbar",
                             kToolbarSig, sizeof(kToolbarSig), 10,
                             retTrueToolbar, sizeof(retTrueToolbar),
                             "Patched KUXToolbar::KUXToolbar Blank Page (0x8d) flag for YJOP PDFs",
                             &matched2);
    if (!matched2) {
        static constexpr uint8_t kToolbarSig5203[] = {
            0x28, 0x46, 0xfa, 0xf0, 0x65, 0xd5, 0x90, 0x21,
            0x28, 0x46, 0xfa, 0xf0, 0x39, 0xd5, 0x8d, 0xf8,
            0x3f, 0x00, 0x28, 0x46, 0xfa, 0xf0, 0x3e, 0xd5
        };
        r2 = patchThumbBytes(api, context, "scribe2025.yjop.blank_page_toolbar",
                             kToolbarSig5203, sizeof(kToolbarSig5203), 10,
                             retTrueToolbar, sizeof(retTrueToolbar),
                             "Patched KUXToolbar::KUXToolbar Blank Page (0x90) flag for YJOP PDFs");
    }
    return r1 ? r1 : r2;
}

// Patch NotetakingFeatureManager::isMultiModalYJOPEnabled() (0x017b3e86 in 5.20.2, 0x018a5226 in 5.20.3)
// to return false when pdfBlankPageFixes is enabled, routing YJOP PDFs through
// setupLegacyReadingExperiencePath (which wires GetYJOPBlankPageNoteProviderQuery,
// SetReadingExperienceQuery, and SetYJOPBlankPageAnchorResolverQuery).
int patchPdfBlankPageFixes(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    static constexpr uint8_t kSig[] = {
        0x10, 0xb5, 0x04, 0x46, 0xff, 0xf7, 0xb2, 0xff,
        0x30, 0xb1, 0x87, 0x21, 0x60, 0x69, 0xbd, 0xe8,
        0x10, 0x40, 0x03, 0x68, 0x9b, 0x68, 0x18, 0x47
    };
    constexpr uint16_t retFalse[] = {0x2000, 0x4770}; // movs r0, #0; bx lr
    bool matched = false;
    const int r = patchThumbBytes(api, context, "scribe2025.yjop.blank_page_fixes",
                                  kSig, sizeof(kSig), 0, retFalse, sizeof(retFalse),
                                  "Patched NotetakingFeatureManager::isMultiModalYJOPEnabled to false for Blank Page ReadingExperience wiring",
                                  &matched);
    if (matched) {
        return r;
    }
    static constexpr uint8_t kSig5203[] = {
        0x10, 0xb5, 0x04, 0x46, 0xff, 0xf7, 0xb9, 0xff,
        0x30, 0xb1, 0x8a, 0x21, 0x60, 0x69, 0xbd, 0xe8,
        0x10, 0x40, 0x03, 0x68, 0x9b, 0x68, 0x18, 0x47
    };
    return patchThumbBytes(api, context, "scribe2025.yjop.blank_page_fixes",
                           kSig5203, sizeof(kSig5203), 0, retFalse, sizeof(retFalse),
                           "Patched NotetakingFeatureManager::isMultiModalYJOPEnabled to false for Blank Page ReadingExperience wiring");
}

// Patch ksdk::notebooks::feature::FeatureUtils::IsNotebooksMetadataMigrationEnabled()
// (0x028c2928 in 5.20.2) to return true, allowing NotebooksMetadataMigrationHandler to
// migrate legacy /var/local/ksdk.content.db notebooks/folders into /var/local/ksdk.asset.db.
int patchNotebooksMetadataMigration(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    static constexpr uint8_t kSig[] = {
        0x40, 0x68, 0x3e, 0x21, 0x10, 0xb5, 0x03, 0x68, 0x9b, 0x68, 0x98, 0x47,
        0x05, 0x4a, 0x04, 0x46, 0x05, 0x49, 0x03, 0x46, 0x04, 0x20, 0x7a, 0x44
    };
    constexpr uint16_t retTrue[] = {0x2001, 0x4770}; // movs r0, #1; bx lr
    return patchThumbBytes(api, context, "scribe2025.notebooks.metadata_migration",
                           kSig, sizeof(kSig), 0, retTrue, sizeof(retTrue),
                           "Patched FeatureUtils::IsNotebooksMetadataMigrationEnabled to return true");
}

// Patch NotetakingFeatureManager::isRealtimeRefineEnabled() const (0x018a4e3c in 5.20.3)
// US marketplace check ("ATVPDKIKX0DER" at 0x018a4f28, `cbz r4, 0x018a4f84` at +18)
// to unconditionally jump to Feature 0x86 check (`b 0x018a4f84`).
int patchRealtimeRefineMarketplace(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    static constexpr uint8_t kSig5203[] = {
        0x26, 0x49, 0x40, 0x46, 0x79, 0x44, 0xe5, 0xf4,
        0x24, 0xe1, 0x04, 0x46, 0x40, 0x46, 0xe5, 0xf4,
        0xa6, 0xe0, 0x1c, 0xb3, 0x22, 0x4a, 0x04, 0x20
    };
    constexpr uint16_t bCheckFeature = 0xe023; // b 0x18a4f84
    return patchThumbBytes(api, context, "scribe2025.scribeai.realtime_refine_marketplace",
                           kSig5203, sizeof(kSig5203), 18, &bCheckFeature, sizeof(bCheckFeature),
                           "Patched NotetakingFeatureManager::isRealtimeRefineEnabled US marketplace check");
}

bool callNextBool0(void *self, const char *sym) {
    using Fn = bool (*)(void *);
    const auto orig = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, sym));
    return orig ? orig(self) : false;
}

bool callNextBoolConst(const void *self, const char *sym) {
    using Fn = bool (*)(const void *);
    const auto orig = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, sym));
    return orig ? orig(self) : false;
}

bool callNextBool1(void *self, int arg, const char *sym) {
    using Fn = bool (*)(void *, int);
    const auto orig = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, sym));
    return orig ? orig(self, arg) : false;
}

} // namespace

// ============================================================================
// 1. Dynamic Config & LIPC Interposition (Notebook Insights & Kindle Planner)
// ============================================================================

extern "C" __attribute__((visibility("default"))) int
getDynamicConfigValue(const char *key, char **value) {
    if (g_masterEnabled && g_scribeAI && inKpp() && key && value &&
        !strcmp(key, "enable.notebook.insights")) {
        *value = strdup("true");
        return 0;
    }
    const auto original = reinterpret_cast<decltype(&getDynamicConfigValue)>(
        dlsym(RTLD_NEXT, "getDynamicConfigValue"));
    return original ? original(key, value) : -1;
}

extern "C" __attribute__((visibility("default"))) LIPCcode LipcGetStringProperty(
    LIPC *connection, const char *source, const char *property, char **value) {
    if (g_masterEnabled && g_scribeAI && inKpp() && source && property && value &&
        !strcmp(source, "com.lab126.dcd") &&
        !strcmp(property, "enable.notebook.insights")) {
        *value = strdup("true");
        return LIPC_OK;
    }
    const auto original = reinterpret_cast<decltype(&LipcGetStringProperty)>(
        dlsym(RTLD_NEXT, "LipcGetStringProperty"));
    return original ? original(connection, source, property, value)
                    : LIPC_ERROR_INTERNAL;
}

// ============================================================================
// 2. Priority 1: Cloud Drive (Google Drive, OneDrive, OneNote, Outlook)
// ============================================================================

// KPPSettings::DeviceFeatureDataProvider::is3PCloudDriveIntegrationEnabledOnDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings25DeviceFeatureDataProvider40is3PCloudDriveIntegrationEnabledOnDeviceEv(
    void *self) {
    if (g_masterEnabled && g_cloudDrive) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPSettings25DeviceFeatureDataProvider40is3PCloudDriveIntegrationEnabledOnDeviceEv");
}

// KPPSettings::DeviceFeatureDataProvider::isKindlePlannerEnabledOnDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings25DeviceFeatureDataProvider30isKindlePlannerEnabledOnDeviceEv(
    void *self) {
    if (g_masterEnabled && g_cloudDrive) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPSettings25DeviceFeatureDataProvider30isKindlePlannerEnabledOnDeviceEv");
}

// KPPSettings::DeviceFeatureDataProvider::isNotebooksRearchitectureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings25DeviceFeatureDataProvider32isNotebooksRearchitectureEnabledEv(
    void *self) {
    if (g_masterEnabled && g_notebookTabRearch) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPSettings25DeviceFeatureDataProvider32isNotebooksRearchitectureEnabledEv");
}

// KPPSettings::DeviceFeatureDataProvider::isOGDevice()
// Must be false so consumer Google Drive, OneDrive, OneNote, and Outlook are enabled!
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings25DeviceFeatureDataProvider10isOGDeviceEv(void *self) {
    if (g_masterEnabled && g_cloudDrive) {
        return false;
    }
    return callNextBool0(
        self, "_ZN11KPPSettings25DeviceFeatureDataProvider10isOGDeviceEv");
}

// KPPExport::native::KPPExportDataProvider::isGPCDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider11isGPCDeviceEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN9KPPExport6native21KPPExportDataProvider11isGPCDeviceEv");
}

// KPPExport::native::KPPExportDataProvider::isOGDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider10isOGDeviceEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return false;
    }
    return callNextBool0(
        self, "_ZN9KPPExport6native21KPPExportDataProvider10isOGDeviceEv");
}

// KPPExport::native::KPPExportDataProvider::isSendToAlexaEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider20isSendToAlexaEnabledEv(void *self) {
    if (g_masterEnabled && g_alexaShare) {
        return true;
    }
    return callNextBool0(
        self, "_ZN9KPPExport6native21KPPExportDataProvider20isSendToAlexaEnabledEv");
}

// KPPExport::native::KPPExportDataProvider::isShareToAlexaEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider21isShareToAlexaEnabledEv(void *self) {
    if (g_masterEnabled && g_alexaShare) {
        return true;
    }
    return callNextBool0(
        self, "_ZN9KPPExport6native21KPPExportDataProvider21isShareToAlexaEnabledEv");
}

// ============================================================================
// 3. Priority 2: 2025 Scribe ("GPC"), Carafe UI, Scribe AI & Notebook Insights
// ============================================================================

// KPPChrome::KPPChromeDataProvider::isGPC()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPChrome21KPPChromeDataProvider5isGPCEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(self, "_ZN9KPPChrome21KPPChromeDataProvider5isGPCEv");
}

// KPPChrome::KPPChromeDataProvider::isCarafeNavigationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPChrome21KPPChromeDataProvider25isCarafeNavigationEnabledEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN9KPPChrome21KPPChromeDataProvider25isCarafeNavigationEnabledEv");
}

// KPPChrome::KPPChromeDataProvider::isNotebooksRearchitectureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPChrome21KPPChromeDataProvider32isNotebooksRearchitectureEnabledEv(void *self) {
    if (g_masterEnabled && g_notebookTabRearch) {
        return true;
    }
    return callNextBool0(
        self, "_ZN9KPPChrome21KPPChromeDataProvider32isNotebooksRearchitectureEnabledEv");
}

// KPPSettings::QuickSettings::QuickSettingsDataProvider::isCarafeNavigationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings13QuickSettings25QuickSettingsDataProvider25isCarafeNavigationEnabledEv(
    void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPSettings13QuickSettings25QuickSettingsDataProvider25isCarafeNavigationEnabledEv");
}

// KPPHomeApp::PlatformUtil::IsGPCDeviceType()
extern "C" __attribute__((visibility("default"))) bool
_ZN10KPPHomeApp12PlatformUtil15IsGPCDeviceTypeEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(self, "_ZN10KPPHomeApp12PlatformUtil15IsGPCDeviceTypeEv");
}

// kpp::home::LaunchpadDataProvider::IsGPCDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN3kpp4home21LaunchpadDataProvider11IsGPCDeviceEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(self, "_ZN3kpp4home21LaunchpadDataProvider11IsGPCDeviceEv");
}

// kpp::home::LaunchpadDataProvider::IsEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN3kpp4home21LaunchpadDataProvider9IsEnabledEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(self, "_ZN3kpp4home21LaunchpadDataProvider9IsEnabledEv");
}

// KPPHomeApp::TutorialDataProvider::isCarafeEnabled() (added in 5.20.3)
extern "C" __attribute__((visibility("default"))) bool
_ZN10KPPHomeApp20TutorialDataProvider15isCarafeEnabledEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(self, "_ZN10KPPHomeApp20TutorialDataProvider15isCarafeEnabledEv");
}

// KPPHomeApp::TutorialDataProvider::isSwipeUpEnabled() (added in 5.20.3)
extern "C" __attribute__((visibility("default"))) bool
_ZN10KPPHomeApp20TutorialDataProvider16isSwipeUpEnabledEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(self, "_ZN10KPPHomeApp20TutorialDataProvider16isSwipeUpEnabledEv");
}

// KPPHomeApp::TutorialDataProvider::isTaskSwitcherEnabled() (added in 5.20.3)
extern "C" __attribute__((visibility("default"))) bool
_ZN10KPPHomeApp20TutorialDataProvider21isTaskSwitcherEnabledEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(self, "_ZN10KPPHomeApp20TutorialDataProvider21isTaskSwitcherEnabledEv");
}

// KPPTaskSwitcher::TaskSwitcherNativeModule::isCarafeTaskSwitcherEnabled() (added in 5.20.3)
extern "C" __attribute__((visibility("default"))) bool
_ZN15KPPTaskSwitcher24TaskSwitcherNativeModule27isCarafeTaskSwitcherEnabledEv(void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN15KPPTaskSwitcher24TaskSwitcherNativeModule27isCarafeTaskSwitcherEnabledEv");
}

// KPPNotebook::Notebook::NotebookDataProvider::isGPCNotebookTemplatePickerEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPNotebook8Notebook20NotebookDataProvider34isGPCNotebookTemplatePickerEnabledEv(
    void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPNotebook8Notebook20NotebookDataProvider34isGPCNotebookTemplatePickerEnabledEv");
}

// KPPNotebook::Notebook::NotebookDataProvider::isNotebooksRearchitectureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPNotebook8Notebook20NotebookDataProvider32isNotebooksRearchitectureEnabledEv(
    void *self) {
    if (g_masterEnabled && g_notebookTabRearch) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPNotebook8Notebook20NotebookDataProvider32isNotebooksRearchitectureEnabledEv");
}

// KPPNotebook::Notebook::NotebookDataProvider::isAIGeneratedNotebookTemplatesEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPNotebook8Notebook20NotebookDataProvider37isAIGeneratedNotebookTemplatesEnabledEv(
    void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPNotebook8Notebook20NotebookDataProvider37isAIGeneratedNotebookTemplatesEnabledEv");
}

// KPPAnnotationNotebook::DeviceInfoUtils::isGPCDevice() const
extern "C" __attribute__((visibility("default"))) bool
_ZNK21KPPAnnotationNotebook15DeviceInfoUtils11isGPCDeviceEv(const void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBoolConst(
        self, "_ZNK21KPPAnnotationNotebook15DeviceInfoUtils11isGPCDeviceEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::checkIsGPCDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl16checkIsGPCDeviceEv(
    void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl16checkIsGPCDeviceEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isScribeAIEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl17isScribeAIEnabledEv(
    void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl17isScribeAIEnabledEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isCarafeNavigationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl25isCarafeNavigationEnabledEv(
    void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl25isCarafeNavigationEnabledEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isCarafeTaskSwitcherEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl27isCarafeTaskSwitcherEnabledEv(
    void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl27isCarafeTaskSwitcherEnabledEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isSystemBottomGestureEnabled() (5.20.3)
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl28isSystemBottomGestureEnabledEv(
    void *self) {
    if (g_masterEnabled && g_carafeUI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl28isSystemBottomGestureEnabledEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isRealtimeRefineEnabled() (5.20.3)
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl23isRealtimeRefineEnabledEv(
    void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl23isRealtimeRefineEnabledEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isFeatureEnabled(Feature)
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl16isFeatureEnabledEN14featurechecker6config7FeatureE(
    void *self, int featureId) {
    if (shouldForceEnableFeature(featureId)) {
        return true;
    }
    return callNextBool1(
        self, featureId,
        "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl16isFeatureEnabledEN14featurechecker6config7FeatureE");
}

// krpp::interface::featureFlags::ReaderFeatureFlags::isFeatureEnabled(Feature)
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp9interface12featureFlags18ReaderFeatureFlags16isFeatureEnabledEN14featurechecker6config7FeatureE(
    void *self, int featureId) {
    if (shouldForceEnableFeature(featureId)) {
        return true;
    }
    return callNextBool1(
        self, featureId,
        "_ZN4krpp9interface12featureFlags18ReaderFeatureFlags16isFeatureEnabledEN14featurechecker6config7FeatureE");
}

// krpp::feature::nonLinearNavigation::StandaloneBEVDataProvider::isScribeAIEnabled() const
extern "C" __attribute__((visibility("default"))) bool
_ZNK4krpp7feature19nonLinearNavigation25StandaloneBEVDataProvider17isScribeAIEnabledEv(
    const void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBoolConst(
        self, "_ZNK4krpp7feature19nonLinearNavigation25StandaloneBEVDataProvider17isScribeAIEnabledEv");
}

// KPPBEV::BEV::FeatureExperimentStatus::isScribeAIWeblabEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN6KPPBEV3BEV23FeatureExperimentStatus23isScribeAIWeblabEnabledEv(void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN6KPPBEV3BEV23FeatureExperimentStatus23isScribeAIWeblabEnabledEv");
}

// KPPScribeAI::ScribeAIDataProvider::isScribeAIFeatureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider24isScribeAIFeatureEnabledEv(void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPScribeAI20ScribeAIDataProvider24isScribeAIFeatureEnabledEv");
}

// KPPScribeAI::ScribeAIDataProvider::isScribeAIWeblabEnabled(const char*)
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider23isScribeAIWeblabEnabledEPKc(
    void *self, const char *weblab) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    using Fn = bool (*)(void *, const char *);
    const auto orig = reinterpret_cast<Fn>(dlsym(
        RTLD_NEXT, "_ZN11KPPScribeAI20ScribeAIDataProvider23isScribeAIWeblabEnabledEPKc"));
    return orig ? orig(self, weblab) : false;
}

// KPPScribeAI::ScribeAIDataProvider::isNotebookInsightsEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider25isNotebookInsightsEnabledEv(void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPScribeAI20ScribeAIDataProvider25isNotebookInsightsEnabledEv");
}

// KPPScribeAI::ScribeAIDataProvider::isAIImageGenerationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider26isAIImageGenerationEnabledEv(void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN11KPPScribeAI20ScribeAIDataProvider26isAIImageGenerationEnabledEv");
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isAIImageGenerationEnabled() (added in 5.20.3)
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl26isAIImageGenerationEnabledEv(
    void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return true;
    }
    return callNextBool0(
        self, "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl26isAIImageGenerationEnabledEv");
}

// KPPScribeAI::ScribeAIDataProvider::isOGDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider10isOGDeviceEv(void *self) {
    if (g_masterEnabled && g_scribeAI) {
        return false;
    }
    return callNextBool0(
        self, "_ZN11KPPScribeAI20ScribeAIDataProvider10isOGDeviceEv");
}

// KPPFieldTest::FieldTestDataProvider::isKFTEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN12KPPFieldTest21FieldTestDataProvider12isKFTEnabledEv(void *self) {
    if (g_masterEnabled) {
        return g_kftMenu;
    }
    return callNextBool0(
        self, "_ZN12KPPFieldTest21FieldTestDataProvider12isKFTEnabledEv");
}

// KPPFieldTest::FieldTestDataProvider::isDeviceEnrolled()
extern "C" __attribute__((visibility("default"))) bool
_ZN12KPPFieldTest21FieldTestDataProvider16isDeviceEnrolledEv(void *self) {
    if (g_masterEnabled) {
        return g_kftMenu;
    }
    return callNextBool0(
        self, "_ZN12KPPFieldTest21FieldTestDataProvider16isDeviceEnrolledEv");
}

// KPPFieldTest::FieldTestDataProvider::isFeatureEnabled(int)
extern "C" __attribute__((visibility("default"))) bool
_ZN12KPPFieldTest21FieldTestDataProvider16isFeatureEnabledEi(
    void *self, int featureId) {
    if (shouldForceEnableFeature(featureId)) {
        return true;
    }
    return callNextBool1(
        self, featureId,
        "_ZN12KPPFieldTest21FieldTestDataProvider16isFeatureEnabledEi");
}

// ============================================================================
// 4. Module Initialization
// ============================================================================

extern "C" __attribute__((visibility("default"))) int
kppmod_init_v2(const kppmod_api_v2 *api, const kppmod_context_v2 *context) {
    if (!inKpp()) {
        return 22;
    }
    if (api->claim_hook(
            context, "scribe2025.clouddrive",
            reinterpret_cast<void *>(
                &_ZN11KPPSettings25DeviceFeatureDataProvider40is3PCloudDriveIntegrationEnabledOnDeviceEv)) ||
        api->claim_hook(
            context, "scribe2025.scribeai",
            reinterpret_cast<void *>(
                &_ZN11KPPScribeAI20ScribeAIDataProvider24isScribeAIFeatureEnabledEv))) {
        return 16;
    }
    detectFirmware();
    loadSettings(context);
    syncKftFeatureToggles();
    if (g_masterEnabled) {
        if (g_carafeUI) {
            patchGpcHelper(api, context);
        }
        if (g_scribeAI && g_is5203) {
            patchRealtimeRefineMarketplace(api, context);
        }
        if (g_notebookTabRearch) {
            patchNotebookTabRearch(api, context);
            patchNotebooksMetadataMigration(api, context);
        }
        if (g_libraryRearchIgnite) {
            patchLibraryRearch(api, context);
        }
        if (g_activeCanvas) {
            patchPdfBlankPage(api, context);
            if (g_pdfBlankPageFixes) {
                patchPdfBlankPageFixes(api, context);
            }
        }
        patchKftEnable(api, context);
        api->log(context, LOG_INFO,
                 "Scribe 2025 (GPC) hooks initialized from saved settings");
    } else {
        api->log(context, LOG_INFO,
                 "Scribe 2025 mod disabled by master switch (modifying nothing)");
    }
    return 0;
}
