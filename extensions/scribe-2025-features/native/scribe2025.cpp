// Native kppmods module to unlock 2025 Kindle Scribe (3rd Gen / "GPC") features
// on the 2022/2024 Kindle Scribe (Cloud Drive: Google Drive / OneDrive / OneNote / Outlook,
// Add to Workspace, Carafe Navigation, GPC Template Picker, Scribe AI, Notebook Insights,
// and Send/Share to Alexa).
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <kppmods/kppmods.h>
#include <link.h>
#include <openlipc.h>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <syslog.h>
#include <unistd.h>

namespace {

bool inKpp() {
    static const bool result = [] {
        char executable[1024];
        const auto n = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
        if (n < 0) {
            return false;
        }
        executable[n] = 0;
        const auto *name = std::strrchr(executable, '/');
        return name && (!std::strcmp(name + 1, "KPPMainAppV2") ||
                        !std::strcmp(name + 1, "KPPMainApp"));
    }();
    return result;
}

void ensureFlagFile(const char *path) {
    int fd = open(path, O_CREAT | O_WRONLY, 0644);
    if (fd >= 0) {
        close(fd);
    }
}

void ensureKftFeatureToggles() {
    mkdir("/var/local/kft", 0755);
    mkdir("/var/local/kft/field_test_toggles", 0755);
    // Built-in FeatureToggleFileStorage in KPPMainAppV2 reads /var/local/kft/field_test_toggles/<FeatureName>
    // and enables each listed FeatureChecker feature unconditionally.
    static constexpr const char *kFeatures[] = {
        "KPPReaderStandaloneNotebook",         // 0x0f (15)
        "ThirdPartyCloudDriveIntegrationEnable", // 0x11 (17)
        "BrowseByWidget",                      // 0x16 (22)
        "AnnotationNotebookS",                 // 0x1d (29)
        "StandaloneNotebookPageManagement",    // 0x1e (30)
        "Outlines",                            // 0x20 (32)
        "AddToWorkspace",                      // 0x21 (33)
        "OnImageWriting",                      // 0x22 (34)
        "HomeLaunchpad",                       // 0x28 (40)
        "FavoritesInWorkspace",                // 0x29 (41)
        "PremiumStylusShape",                  // 0x2b (43)
        "NotebookToolbarAutoRefineShapeToggle",// 0x2c (44)
        "PDOC_THUMBNAILS",                     // 0x31 (49)
        "UCM-QN",                              // 0x35 (53)
        "PinnableContent",                     // 0x3b (59)
        "GPCNotebookTemplatePicker",           // 0x3d (61)
        "CloudShapes",                         // 0x43 (67)
        "LibraryGenres",                       // 0x4e (78)
        "ScribeAIWritingBW",                   // 0x52 (82)
        "SendToAlexaPdocs",                    // 0x5a (90)
        "SendToAlexaStandAloneNotebooks",      // 0x5b (91)
        "StandaloneNotebookPageColorSetting",  // 0x5c (92)
        "OneDriveFilter",                      // 0x5e (94)
        "KPPChrome",                           // 0x62 (98)
        "LassoCabV2",                          // 0x63 (99)
        "CloudDriveWorkspaceIngress",          // 0x64 (100)
        "CarafeNavigation",                    // 0x66 (102)
        "NativeStoreSearch",                   // 0x69 (105)
        "CogniSearch",                         // 0x6a (106)
        "LibraryIndexerSearch",                // 0x6b (107)
        "LibraryIndexerData",                  // 0x6c (108)
        "YJOPHandwrittenStickyNotes",          // 0x6f (111)
        "CLOUDDRIVE_BP_DEVICE",                // 0x71 (113)
        "ADDTOWORKSPACE_BP",                   // 0x72 (114)
        "SherpaInBookSearch",                  // 0x74 (116)
        "WorkspaceSuggestedFilters",           // 0x82 (130)
        "CreateNotebookV2",                    // 0x85 (133)
        "MultiModalYJOP",                      // 0x87 (135)
        "NotebookLineAngleGuides",             // 0x88 (136)
        "YjopStructuredAnnotations",           // 0x8a (138)
        "YjopMarginExpansion",                 // 0x8c (140)
        "NotebookNewShapes",                   // 0x8f (143)
        "AssetPickerSearch",                   // 0x94 (148)
        "ShareWithAlexa"                       // 0x97 (151)
    };
    static constexpr const char *kDisabledFeatures[] = {
        "NotebookTabRearchitecture",
        "LibraryRearchitecture",
        "WorkspaceMigrationToFastSync",
        "LibraryFastSyncEreader"
    };
    char path[256];
    for (const char *feat : kDisabledFeatures) {
        std::snprintf(path, sizeof(path), "/var/local/kft/field_test_toggles/%s", feat);
        unlink(path);
    }
    for (const char *feat : kFeatures) {
        std::snprintf(path, sizeof(path), "/var/local/kft/field_test_toggles/%s", feat);
        ensureFlagFile(path);
    }
    // Also create built-in FeatureChecker file-flag overrides:
    ensureFlagFile("/var/local/ENABLE_CARAFE");
    ensureFlagFile("/var/local/ENABLE_KPP_CHROME");
    ensureFlagFile("/var/local/ENABLE_LIBRARY_GENRES");
}

bool shouldForceEnableFeature(int featureId) {
    switch (featureId) {
    case 0x0f: // KPPReaderStandaloneNotebook
    case 0x11: // ThirdPartyCloudDriveIntegrationEnable
    case 0x16: // BrowseByWidget
    case 0x1d: // AnnotationNotebookS
    case 0x1e: // StandaloneNotebookPageManagement
    case 0x20: // Outlines
    case 0x21: // AddToWorkspace
    case 0x22: // OnImageWriting
    case 0x28: // HomeLaunchpad
    case 0x29: // FavoritesInWorkspace
    case 0x2b: // PremiumStylusShape
    case 0x2c: // NotebookToolbarAutoRefineShapeToggle
    case 0x31: // PDOC_THUMBNAILS
    case 0x35: // UCM-QN
    case 0x3b: // PinnableContent
    case 0x3d: // GPCNotebookTemplatePicker
    case 0x43: // CloudShapes
    case 0x4e: // LibraryGenres
    case 0x52: // ScribeAIWritingBW
    case 0x5a: // SendToAlexaPdocs
    case 0x5b: // SendToAlexaStandAloneNotebooks
    case 0x5c: // StandaloneNotebookPageColorSetting
    case 0x5e: // OneDriveFilter
    case 0x62: // KPPChrome
    case 0x63: // LassoCabV2
    case 0x64: // CloudDriveWorkspaceIngress
    case 0x66: // CarafeNavigation
    case 0x67: // KindlePlanner
    case 0x69: // NativeStoreSearch
    case 0x6a: // CogniSearch
    case 0x6b: // LibraryIndexerSearch
    case 0x6c: // LibraryIndexerData
    case 0x6f: // YJOPHandwrittenStickyNotes
    case 0x70: // ShadowDrive
    case 0x71: // CLOUDDRIVE_BP_DEVICE
    case 0x72: // ADDTOWORKSPACE_BP
    case 0x74: // SherpaInBookSearch
    case 0x82: // WorkspaceSuggestedFilters
    case 0x85: // CreateNotebookV2
    case 0x87: // MultiModalYJOP
    case 0x88: // NotebookLineAngleGuides
    case 0x8a: // YjopStructuredAnnotations
    case 0x8c: // YjopMarginExpansion
    case 0x8f: // NotebookNewShapes
    case 0x94: // AssetPickerSearch
    case 0x97: // ShareWithAlexa
        return true;
    default:
        return false;
    }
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
    // Unique sequence inside 0x028cf27c at offset +0x2e (0x028cf2aa):
    // ldr r3, [r0]; ldr r3, [r3, #0x44]; blx r3; mov r4, r0; ldr r0, [sp];
    // ldr r3, [r0]; ldr r3, [r3, #0x4c]; blx r3; subs r4, #0x14; cmp r4, #0x1;
    // ite hi; movhi r4, r0; movls r4, #0x1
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
        while ((it = std::search(it, end, kSig, kSig + sizeof(kSig))) != end) {
            if (it - begin >= 0x2e) {
                auto *fnStart = it - 0x2e;
                uint16_t pushInsn = 0;
                std::memcpy(&pushInsn, fnStart, 2);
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
        api->log(context, LOG_INFO,
                 "FeatureChecker GPC helper signature not uniquely matched; relying on symbol hooks and KFT");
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
    std::memcpy(gate.address, retTrue, sizeof(retTrue));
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
    // Unique sequence at 0x028d1662..0x028d1676:
    // movs r3, #0x0; movs r0, #0x54; str r6, [sp, #0x10]; add.w r8, sp, #0x10;
    // add r6, sp, #0xc; add.w r9, sp, #0x8; str r3, [sp, #0x4]; strd r3, r5, [sp, #8]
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
        while ((it = std::search(it, end, kSig, kSig + sizeof(kSig))) != end) {
            if (it + 0x22 <= end) {
                auto *movR3 = it + 0x1a;
                uint16_t insn = 0;
                std::memcpy(&insn, movR3, 2);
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
        api->log(context, LOG_INFO,
                 "FieldTestService KFT enable signature not uniquely matched; relying on symbol hooks");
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
    std::memcpy(gate.address, &movR3True, sizeof(movR3True));
    __builtin___clear_cache(reinterpret_cast<char *>(gate.address),
                            reinterpret_cast<char *>(gate.address + 2));
    mprotect(reinterpret_cast<void *>(page), end - page, PROT_READ | PROT_EXEC);
    api->log(context, LOG_INFO, "Patched FieldTestService to enable KFT file toggles");
    return 0;
}

} // namespace

// ============================================================================
// 1. Dynamic Config & LIPC Interposition (Notebook Insights & Kindle Planner)
// ============================================================================

extern "C" __attribute__((visibility("default"))) int
getDynamicConfigValue(const char *key, char **value) {
    if (inKpp() && key && value && !std::strcmp(key, "enable.notebook.insights")) {
        *value = strdup("true");
        return 0;
    }
    const auto original = reinterpret_cast<decltype(&getDynamicConfigValue)>(
        dlsym(RTLD_NEXT, "getDynamicConfigValue"));
    return original ? original(key, value) : -1;
}

extern "C" __attribute__((visibility("default"))) LIPCcode LipcGetStringProperty(
    LIPC *connection, const char *source, const char *property, char **value) {
    if (inKpp() && source && property && value &&
        !std::strcmp(source, "com.lab126.dcd") &&
        !std::strcmp(property, "enable.notebook.insights")) {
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
    void * /*this*/) {
    return true;
}

// KPPSettings::DeviceFeatureDataProvider::isKindlePlannerEnabledOnDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings25DeviceFeatureDataProvider30isKindlePlannerEnabledOnDeviceEv(
    void * /*this*/) {
    return true;
}

// KPPSettings::DeviceFeatureDataProvider::isNotebooksRearchitectureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings25DeviceFeatureDataProvider32isNotebooksRearchitectureEnabledEv(
    void * /*this*/) {
    return true;
}

// KPPSettings::DeviceFeatureDataProvider::isOGDevice()
// Must be false so consumer Google Drive, OneDrive, OneNote, and Outlook are enabled!
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings25DeviceFeatureDataProvider10isOGDeviceEv(void * /*this*/) {
    return false;
}

// KPPExport::native::KPPExportDataProvider::isGPCDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider11isGPCDeviceEv(void * /*this*/) {
    return true;
}

// KPPExport::native::KPPExportDataProvider::isOGDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider10isOGDeviceEv(void * /*this*/) {
    return false;
}

// KPPExport::native::KPPExportDataProvider::isSendToAlexaEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider20isSendToAlexaEnabledEv(void * /*this*/) {
    return true;
}

// KPPExport::native::KPPExportDataProvider::isShareToAlexaEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPExport6native21KPPExportDataProvider21isShareToAlexaEnabledEv(void * /*this*/) {
    return true;
}

// ============================================================================
// 3. Priority 2: 2025 Scribe ("GPC"), Carafe UI, Scribe AI & Notebook Insights
// ============================================================================

// KPPChrome::KPPChromeDataProvider::isGPC()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPChrome21KPPChromeDataProvider5isGPCEv(void * /*this*/) {
    return true;
}

// KPPChrome::KPPChromeDataProvider::isCarafeNavigationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPChrome21KPPChromeDataProvider25isCarafeNavigationEnabledEv(void * /*this*/) {
    return true;
}

// KPPChrome::KPPChromeDataProvider::isNotebooksRearchitectureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN9KPPChrome21KPPChromeDataProvider32isNotebooksRearchitectureEnabledEv(
    void * /*this*/) {
    return false;
}

// KPPSettings::QuickSettings::QuickSettingsDataProvider::isCarafeNavigationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPSettings13QuickSettings25QuickSettingsDataProvider25isCarafeNavigationEnabledEv(
    void * /*this*/) {
    return true;
}

// KPPHomeApp::PlatformUtil::IsGPCDeviceType()
extern "C" __attribute__((visibility("default"))) bool
_ZN10KPPHomeApp12PlatformUtil15IsGPCDeviceTypeEv(void * /*this*/) {
    return true;
}

// kpp::home::LaunchpadDataProvider::IsGPCDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN3kpp4home21LaunchpadDataProvider11IsGPCDeviceEv(void * /*this*/) {
    return true;
}

// kpp::home::LaunchpadDataProvider::IsEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN3kpp4home21LaunchpadDataProvider9IsEnabledEv(void * /*this*/) {
    return true;
}

// KPPNotebook::Notebook::NotebookDataProvider::isGPCNotebookTemplatePickerEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPNotebook8Notebook20NotebookDataProvider34isGPCNotebookTemplatePickerEnabledEv(
    void * /*this*/) {
    return true;
}

// KPPNotebook::Notebook::NotebookDataProvider::isNotebooksRearchitectureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPNotebook8Notebook20NotebookDataProvider32isNotebooksRearchitectureEnabledEv(
    void * /*this*/) {
    return false;
}

// KPPNotebook::Notebook::NotebookDataProvider::isAIGeneratedNotebookTemplatesEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPNotebook8Notebook20NotebookDataProvider37isAIGeneratedNotebookTemplatesEnabledEv(
    void * /*this*/) {
    return true;
}

// KPPAnnotationNotebook::DeviceInfoUtils::isGPCDevice() const
extern "C" __attribute__((visibility("default"))) bool
_ZNK21KPPAnnotationNotebook15DeviceInfoUtils11isGPCDeviceEv(const void * /*this*/) {
    return true;
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::checkIsGPCDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl16checkIsGPCDeviceEv(
    void * /*this*/) {
    return true;
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isScribeAIEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl17isScribeAIEnabledEv(
    void * /*this*/) {
    return true;
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isCarafeNavigationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl25isCarafeNavigationEnabledEv(
    void * /*this*/) {
    return true;
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isCarafeTaskSwitcherEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl27isCarafeTaskSwitcherEnabledEv(
    void * /*this*/) {
    return true;
}

// krpp::feature::featureFlags::ReaderFeatureFlagsImpl::isFeatureEnabled(Feature)
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl16isFeatureEnabledEN14featurechecker6config7FeatureE(
    void *self, int featureId) {
    if (shouldForceEnableFeature(featureId)) {
        return true;
    }
    using Fn = bool (*)(void *, int);
    static const auto orig = reinterpret_cast<Fn>(dlsym(
        RTLD_NEXT,
        "_ZN4krpp7feature12featureFlags22ReaderFeatureFlagsImpl16isFeatureEnabledEN14featurechecker6config7FeatureE"));
    return orig ? orig(self, featureId) : false;
}

// krpp::interface::featureFlags::ReaderFeatureFlags::isFeatureEnabled(Feature)
extern "C" __attribute__((visibility("default"))) bool
_ZN4krpp9interface12featureFlags18ReaderFeatureFlags16isFeatureEnabledEN14featurechecker6config7FeatureE(
    void *self, int featureId) {
    if (shouldForceEnableFeature(featureId)) {
        return true;
    }
    using Fn = bool (*)(void *, int);
    static const auto orig = reinterpret_cast<Fn>(dlsym(
        RTLD_NEXT,
        "_ZN4krpp9interface12featureFlags18ReaderFeatureFlags16isFeatureEnabledEN14featurechecker6config7FeatureE"));
    return orig ? orig(self, featureId) : false;
}

// krpp::feature::nonLinearNavigation::StandaloneBEVDataProvider::isScribeAIEnabled() const
extern "C" __attribute__((visibility("default"))) bool
_ZNK4krpp7feature19nonLinearNavigation25StandaloneBEVDataProvider17isScribeAIEnabledEv(
    const void * /*this*/) {
    return true;
}

// KPPBEV::BEV::FeatureExperimentStatus::isScribeAIWeblabEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN6KPPBEV3BEV23FeatureExperimentStatus23isScribeAIWeblabEnabledEv(void * /*this*/) {
    return true;
}

// KPPScribeAI::ScribeAIDataProvider::isScribeAIFeatureEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider24isScribeAIFeatureEnabledEv(void * /*this*/) {
    return true;
}

// KPPScribeAI::ScribeAIDataProvider::isScribeAIWeblabEnabled(const char*)
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider23isScribeAIWeblabEnabledEPKc(
    void * /*this*/, const char * /*weblab*/) {
    return true;
}

// KPPScribeAI::ScribeAIDataProvider::isNotebookInsightsEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider25isNotebookInsightsEnabledEv(void * /*this*/) {
    return true;
}

// KPPScribeAI::ScribeAIDataProvider::isAIImageGenerationEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider26isAIImageGenerationEnabledEv(void * /*this*/) {
    return true;
}

// KPPScribeAI::ScribeAIDataProvider::isOGDevice()
extern "C" __attribute__((visibility("default"))) bool
_ZN11KPPScribeAI20ScribeAIDataProvider10isOGDeviceEv(void * /*this*/) {
    return false;
}

// KPPFieldTest::FieldTestDataProvider::isKFTEnabled()
extern "C" __attribute__((visibility("default"))) bool
_ZN12KPPFieldTest21FieldTestDataProvider12isKFTEnabledEv(void * /*this*/) {
    return true;
}

// KPPFieldTest::FieldTestDataProvider::isDeviceEnrolled()
extern "C" __attribute__((visibility("default"))) bool
_ZN12KPPFieldTest21FieldTestDataProvider16isDeviceEnrolledEv(void * /*this*/) {
    return true;
}

// KPPFieldTest::FieldTestDataProvider::isFeatureEnabled(int)
extern "C" __attribute__((visibility("default"))) bool
_ZN12KPPFieldTest21FieldTestDataProvider16isFeatureEnabledEi(
    void *self, int featureId) {
    if (shouldForceEnableFeature(featureId)) {
        return true;
    }
    using Fn = bool (*)(void *, int);
    static const auto orig = reinterpret_cast<Fn>(dlsym(
        RTLD_NEXT, "_ZN12KPPFieldTest21FieldTestDataProvider16isFeatureEnabledEi"));
    return orig ? orig(self, featureId) : false;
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
    ensureKftFeatureToggles();
    patchGpcHelper(api, context);
    patchKftEnable(api, context);
    api->log(context, LOG_INFO,
             "Scribe 2025 (GPC) Cloud Drive, Workspace, Carafe & Scribe AI hooks initialized");
    return 0;
}
