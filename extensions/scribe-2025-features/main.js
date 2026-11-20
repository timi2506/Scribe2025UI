// UI extension to unlock 2025 Kindle Scribe (3rd Gen / GPC) Cloud Drive (Google Drive,
// OneDrive, OneNote, Outlook), Add to Workspace, Carafe UI, Scribe AI, Notebook Insights,
// and Alexa Share features on the 2022/2024 Kindle Scribe, with per-feature toggles in
// Settings -> Extensions -> Scribe 2025 Features.

import { useState } from 'react';
import { useExtension, useSetting } from '@kppmods/react';

const FEATURE_GROUPS = {
  cloudDrive: {
    title: 'Google Drive, OneDrive & Workspace',
    description:
      'Enable Google Drive, Microsoft OneDrive, OneNote, Outlook, and Add to Workspace.',
    truePredicates: [
      ['DeviceFeatureDataProvider', 'is3PCloudDriveIntegrationEnabledOnDevice'],
      ['DeviceFeatureDataProvider', 'isKindlePlannerEnabledOnDevice'],
      ['DeviceFeatureDataProvider', 'isNotebooksRearchitectureEnabled'],
      ['CloudDriveDataProvider', 'isCloudDriveBPDeviceEnabled'],
      ['CloudDriveDataProvider', 'isAddToWorkspaceEnabled'],
      ['CloudDriveDataProvider', 'isServerSideFilterEnabled'],
      ['CloudDriveDataProvider', 'isShadowDriveEnabled']
    ],
    falsePredicates: [
      ['DeviceFeatureDataProvider', 'isOGDevice'],
      ['CloudDriveDataProvider', 'isOGDevice']
    ],
    weblabs: {
      KINDLE_FEATURE_1442062: 'T1', // CLOUDDRIVE_BP_DEVICE
      KINDLE_FEATURE_1421422: 'T1', // CloudDriveWorkspaceIngress
      KINDLE_EINK_ADDTOWORKSPACE_1433941: 'T1', // ADDTOWORKSPACE_BP
      KINDLE_FEATURE_1288807: 'T1', // ADD_TO_WORKSPACE
      KINDLE_FEATURE_1345325: 'T1', // SHOW_IMPORTED_FILES
      KINDLE_EINK_ONEDRIVE_FILTER_1357613: 'T1', // OneDriveFilter
      KINDLE_FEATURE_1416438: 'T1', // WorkspaceSuggestedFilters
      KINDLE_ASSET_PICKER_SEARCH_1438710: 'T1' // AssetPickerSearch
    },
    kftIds: [0x11, 0x21, 0x29, 0x5e, 0x64, 0x67, 0x70, 0x71, 0x72, 0x82, 0x94]
  },
  scribeAI: {
    title: 'Scribe AI & Notebook Insights',
    description:
      'Enable Scribe AI handwriting refinement, summarization, AI templates, and Notebook Insights Q&A.',
    truePredicates: [
      ['NotebookDataProvider', 'isAIGeneratedNotebookTemplatesEnabled'],
      ['ScribeAIDataProvider', 'isScribeAIFeatureEnabled'],
      ['ScribeAIDataProvider', 'isScribeAIWeblabEnabled'],
      ['ScribeAIDataProvider', 'isNotebookInsightsEnabled'],
      ['ScribeAIDataProvider', 'isAIImageGenerationEnabled']
    ],
    falsePredicates: [['ScribeAIDataProvider', 'isOGDevice']],
    weblabs: {
      KINDLE_FEATURE_SAIT_W_BW_1229871: 'T1',
      KINDLE_FEATURE_SAIT_W_C_1229872: 'T1',
      KINDLE_FEATURE_QNA_W_BW_1279927: 'T1',
      KINDLE_FEATURE_QNA_W_C_1279928: 'T1',
      KINDLE_FEATURE_AI_TEMPLATES_1371812: 'T1'
    },
    kftIds: [0x52]
  },
  carafeUI: {
    title: '2025 Carafe Sidebar & Scribe UI',
    description:
      'Enable the 2025 Carafe left sidebar, GPC template picker, Launchpad, and Chrome UI.',
    truePredicates: [
      ['KPPExportDataProvider', 'isGPCDevice'],
      ['KPPChromeDataProvider', 'isGPC'],
      ['KPPChromeDataProvider', 'isCarafeNavigationEnabled'],
      ['QuickSettingsDataProvider', 'isCarafeNavigationEnabled'],
      ['PlatformUtil', 'IsGPCDeviceType'],
      ['LaunchpadDataProvider', 'IsGPCDevice'],
      ['LaunchpadDataProvider', 'IsEnabled'],
      ['NotebookDataProvider', 'isGPCNotebookTemplatePickerEnabled']
    ],
    falsePredicates: [
      ['KPPExportDataProvider', 'isOGDevice'],
      ['PlatformUtil', 'isOGDevice']
    ],
    weblabs: {
      KINDLE_EINK_NOTEBOOK_METADATA_SYNC_1418293: 'T1'
    },
    kftIds: [0x16, 0x1d, 0x1e, 0x28, 0x31, 0x35, 0x3d, 0x4e, 0x62, 0x66, 0x85]
  },
  activeCanvas: {
    title: 'Active Canvas & Margin Expansion',
    description:
      'Write directly on book images, expand margins, and use handwritten sticky notes.',
    truePredicates: [],
    falsePredicates: [],
    weblabs: {
      KINDLE_FEATURE_1340932: 'T1' // OnImageWriting
    },
    kftIds: [0x22, 0x6f, 0x87, 0x8a, 0x8c]
  },
  stylusShapes: {
    title: 'Stylus Shapes, Guides & Outlines',
    description:
      'Auto-refine shapes, line angle guides, Lasso CAB V2, Outlines, and page colors.',
    truePredicates: [],
    falsePredicates: [],
    weblabs: {
      KINDLE_FEATURE_1258779: 'T1', // Outlines
      KINDLE_FEATURE_1438633: 'T1', // PremiumStylusShape
      KINDLE_FEATURE_1441721: 'T1', // NotebookToolbarAutoRefineShapeToggle
      NOTEBOOK_NEW_SHAPES_1438534: 'T1', // NotebookNewShapes
      KINDLE_FEATURE_1425050: 'T1', // NotebookLineAngleGuides
      KINDLE_FEATURE_1383744: 'T1', // LassoCabV2
      KINDLE_FEATURE_1236033: 'T1' // StandaloneNotebookPageColorSetting
    },
    kftIds: [0x20, 0x2b, 0x2c, 0x43, 0x5c, 0x63, 0x88, 0x8f]
  },
  cogniSearch: {
    title: 'CogniSearch, Sherpa & Pinned Content',
    description:
      'Enable CogniSearch, Sherpa in-book search, Native Store Search, and Pinned Content.',
    truePredicates: [],
    falsePredicates: [],
    weblabs: {
      KINDLE_EINK_PINNED_CONTENT_SCRIBE_DEVICES_1360547: 'T1',
      KINDLE_SEARCH_1418898: 'T1',
      KINDLE_SEARCH_1452660: 'T1',
      KINDLE_SEARCH_1423067: 'T1',
      KINDLE_SEARCH_1423081: 'T1',
      KINDLE_FEATURE_1387068: 'T1'
    },
    kftIds: [0x3b, 0x69, 0x6a, 0x6b, 0x6c, 0x74]
  },
  alexaShare: {
    title: 'Send & Share to Alexa',
    description: 'Enable Send to Alexa+ and Share with Alexa in notebooks and personal docs.',
    truePredicates: [
      ['KPPExportDataProvider', 'isSendToAlexaEnabled'],
      ['KPPExportDataProvider', 'isShareToAlexaEnabled']
    ],
    falsePredicates: [],
    weblabs: {
      KINDLE_FEATURE_STA_1339206: 'T1',
      KINDLE_FEATURE_STA_STANDALONE_NOTEBOOK_1346625: 'T1',
      KINDLE_FEATURE_SHARE_WITH_ALEXA_1437362: 'T1'
    },
    kftIds: [0x5a, 0x5b, 0x97]
  },
  kftMenu: {
    title: 'Kindle Field Test (KFT) Menu',
    description: 'Show the built-in Kindle Field Test debug menu inside Kindle Settings.',
    truePredicates: [
      ['KPPFieldTestDataProvider', 'isKFTEnabled'],
      ['KPPFieldTestDataProvider', 'isDeviceEnrolled']
    ],
    falsePredicates: [],
    weblabs: {},
    kftIds: []
  },
  notebookTabRearch: {
    title: 'Notebook Tab Rearchitecture (Exp.)',
    description: 'Enable 2025 NotebookTabRearchitecture (0x0b) & isNotebooksRearchitectureEnabled.',
    truePredicates: [
      ['KPPChromeDataProvider', 'isNotebooksRearchitectureEnabled'],
      ['NotebookDataProvider', 'isNotebooksRearchitectureEnabled']
    ],
    falsePredicates: [],
    weblabs: { KINDLE_FEATURE_1290437: 'T1' },
    disabledWeblabs: { KINDLE_FEATURE_1290437: 'C' },
    kftIds: [0x0b]
  },
  libraryRearchIgnite: {
    title: 'Library Rearchitecture / Ignite (Exp.)',
    description: 'Enable LibraryRearchitecture (0x49) & AM_IGNITE_LIBRARY_REARCH_* weblabs.',
    truePredicates: [],
    falsePredicates: [],
    weblabs: {
      KINDLE_FEATURE_1295843: 'T1',
      AM_IGNITE_LIBRARY_REARCH_EINK_1291637: 'T1',
      AM_IGNITE_LIBRARY_REARCH_EINK_GPC_1459484: 'T1'
    },
    disabledWeblabs: {
      KINDLE_FEATURE_1295843: 'C',
      AM_IGNITE_LIBRARY_REARCH_EINK_1291637: 'C',
      AM_IGNITE_LIBRARY_REARCH_EINK_GPC_1459484: 'C'
    },
    kftIds: [0x49]
  },
  workspaceFastSync: {
    title: 'Workspace FastSync Migration (Exp.)',
    description: 'Enable WorkspaceMigrationToFastSync (0x4b) weblabs.',
    truePredicates: [],
    falsePredicates: [],
    weblabs: {
      WORKSPACE_MIGRATION_TO_FASTSYNC_1371819: 'T1',
      WORKSPACE_MIGRATION_TO_FASTSYNC_NOGPC_1378947: 'T1',
      KINDLE_FEATURE_1354079: 'T1'
    },
    disabledWeblabs: {
      WORKSPACE_MIGRATION_TO_FASTSYNC_1371819: 'C',
      WORKSPACE_MIGRATION_TO_FASTSYNC_NOGPC_1378947: 'C',
      KINDLE_FEATURE_1354079: 'C'
    },
    kftIds: [0x4b]
  },
  libraryFastSync: {
    title: 'Library FastSync Ereader (Exp.)',
    description: 'Enable LibraryFastSyncEreader (0x4d).',
    truePredicates: [],
    falsePredicates: [],
    weblabs: {},
    kftIds: [0x4d]
  }
};

const SETTING_ORDER = [
  ['cloudDrive', true],
  ['scribeAI', true],
  ['carafeUI', true],
  ['alexaShare', true],
  ['activeCanvas', true],
  ['stylusShapes', true],
  ['cogniSearch', true],
  ['kftMenu', false],
  ['notebookTabRearch', false],
  ['libraryRearchIgnite', false],
  ['workspaceFastSync', false],
  ['libraryFastSync', false]
];

function Scribe2025Settings({ PageContainer, ToggleRow, Separator, NavigationRow }) {
  const extension = useExtension();
  const [masterEnabled, setMasterEnabled] = useSetting('enabled', true);
  const [cloudDrive, setCloudDrive] = useSetting('cloudDrive', true);
  const [scribeAI, setScribeAI] = useSetting('scribeAI', true);
  const [carafeUI, setCarafeUI] = useSetting('carafeUI', true);
  const [alexaShare, setAlexaShare] = useSetting('alexaShare', true);
  const [activeCanvas, setActiveCanvas] = useSetting('activeCanvas', true);
  const [stylusShapes, setStylusShapes] = useSetting('stylusShapes', true);
  const [cogniSearch, setCogniSearch] = useSetting('cogniSearch', true);
  const [kftMenu, setKftMenu] = useSetting('kftMenu', false);
  const [notebookTabRearch, setNotebookTabRearch] = useSetting('notebookTabRearch', false);
  const [libraryRearchIgnite, setLibraryRearchIgnite] = useSetting('libraryRearchIgnite', false);
  const [workspaceFastSync, setWorkspaceFastSync] = useSetting('workspaceFastSync', false);
  const [libraryFastSync, setLibraryFastSync] = useSetting('libraryFastSync', false);
  const [pendingReload, setPendingReload] = useState(false);
  const [reloading, setReloading] = useState(false);
  const [error, setError] = useState(null);

  const values = {
    enabled: masterEnabled,
    cloudDrive,
    scribeAI,
    carafeUI,
    alexaShare,
    activeCanvas,
    stylusShapes,
    cogniSearch,
    kftMenu,
    notebookTabRearch,
    libraryRearchIgnite,
    workspaceFastSync,
    libraryFastSync
  };
  const setters = {
    enabled: setMasterEnabled,
    cloudDrive: setCloudDrive,
    scribeAI: setScribeAI,
    carafeUI: setCarafeUI,
    alexaShare: setAlexaShare,
    activeCanvas: setActiveCanvas,
    stylusShapes: setStylusShapes,
    cogniSearch: setCogniSearch,
    kftMenu: setKftMenu,
    notebookTabRearch: setNotebookTabRearch,
    libraryRearchIgnite: setLibraryRearchIgnite,
    workspaceFastSync: setWorkspaceFastSync,
    libraryFastSync: setLibraryFastSync
  };

  function toggle(key) {
    if (reloading) return;
    setError(null);
    setPendingReload(true);
    setters[key](!values[key]).catch((e) => {
      setError(e && e.message ? e.message : 'Could not save setting');
    });
  }

  async function reloadUI() {
    if (reloading) return;
    setReloading(true);
    setError(null);
    try {
      await extension.exec(
        '[ -f /var/local/kindle-opkg/env ] && . /var/local/kindle-opkg/env; ' +
          'if command -v kppmod >/dev/null 2>&1; then kppmod reload scribe-2025-features; ' +
          'elif [ -x /var/run/eink-sdk/usr/bin/kppmod ]; then /var/run/eink-sdk/usr/bin/kppmod reload scribe-2025-features; ' +
          'else restart kppmainapp; fi',
        { user: 'root', timeout: 30 }
      );
    } catch (e) {
      setError(e && e.message ? e.message : 'Could not reload UI');
      setReloading(false);
    }
  }

  return (
    <PageContainer>
      <NavigationRow
        widgetId="kppmods-scribe2025-apply"
        title={reloading ? 'Reloading UI…' : 'Apply & Reload UI'}
        description={
          pendingReload
            ? 'Changes saved. Tap here to restart KPP and apply native changes.'
            : 'Restart KPP to apply all native and UI changes after toggling features.'
        }
        isShowNavigationIcon={false}
        disabled={reloading}
        onPress={reloadUI}
      />
      <Separator />
      <ToggleRow
        widgetId="kppmods-scribe2025-enabled"
        title="Enable Scribe 2025 Mod"
        description="Master switch. When OFF, the mod modifies nothing (tap Apply & Reload UI)."
        currentState={!!masterEnabled}
        disabled={reloading}
        onPress={() => toggle('enabled')}
      />
      {SETTING_ORDER.map(([key]) => {
        const group = FEATURE_GROUPS[key];
        return (
          <>
            <Separator />
            <ToggleRow
              key={key}
              widgetId={`kppmods-scribe2025-${key}`}
              title={group.title}
              description={group.description}
              currentState={!!values[key]}
              disabled={reloading || !masterEnabled}
              onPress={() => toggle(key)}
            />
          </>
        );
      })}
      {error ? (
        <NavigationRow
          title="Could not save setting"
          description={error}
          isShowNavigationIcon={false}
        />
      ) : null}
    </PageContainer>
  );
}

export function activate(extension) {
  const { RN } = extension;
  const NativeModules = RN.NativeModules || {};
  const originals = new Map();
  let activeWeblabs = {};

  function getOriginal(moduleName, methodName) {
    const mod = NativeModules[moduleName];
    if (!mod || typeof mod[methodName] !== 'function') return null;
    const key = moduleName + '.' + methodName;
    if (!originals.has(key)) {
      originals.set(key, mod[methodName]);
    }
    return { mod, orig: originals.get(key) };
  }

  function setMethod(moduleName, methodName, fn) {
    const entry = getOriginal(moduleName, methodName);
    if (!entry) return false;
    try {
      entry.mod[methodName] = fn;
      return entry.mod[methodName] === fn;
    } catch (_) {
      return false;
    }
  }

  function restoreMethod(moduleName, methodName) {
    const entry = getOriginal(moduleName, methodName);
    if (!entry) return;
    try {
      entry.mod[methodName] = entry.orig;
    } catch (_) {}
  }

  function installWeblabHooks() {
    ['Weblab', 'KPPWeblab', 'WeblabDataProvider'].forEach((modName) => {
      ['getAndTriggerWeblabTreatment', 'getWeblabTreatment'].forEach((fnName) => {
        const entry = getOriginal(modName, fnName);
        if (!entry) return;
        const boundOrig = entry.orig.bind(entry.mod);
        setMethod(modName, fnName, (weblabName, ...rest) => {
          if (weblabName && Object.prototype.hasOwnProperty.call(activeWeblabs, weblabName)) {
            return activeWeblabs[weblabName];
          }
          return boundOrig(weblabName, ...rest);
        });
      });
    });
  }

  function applySettings() {
    const masterEnabled = !!extension.settings.get('enabled', true);
    const nextWeblabs = {};
    const kft = NativeModules.KPPFieldTestDataProvider;
    const hasKft =
      kft && typeof kft.setEnrollmentStatus === 'function' && typeof kft.setFeatureStatus === 'function';

    if (masterEnabled && hasKft) {
      try {
        kft.setEnrollmentStatus(true);
      } catch (_) {}
    }

    let enabledCount = 0;
    SETTING_ORDER.forEach(([key, defVal]) => {
      const enabled = masterEnabled && !!extension.settings.get(key, defVal);
      const group = FEATURE_GROUPS[key];
      if (enabled) {
        enabledCount++;
        group.truePredicates.forEach(([m, fn]) => setMethod(m, fn, () => true));
        group.falsePredicates.forEach(([m, fn]) => setMethod(m, fn, () => false));
        Object.assign(nextWeblabs, group.weblabs);
      } else {
        group.truePredicates.forEach(([m, fn]) => restoreMethod(m, fn));
        group.falsePredicates.forEach(([m, fn]) => restoreMethod(m, fn));
        if (masterEnabled && group.disabledWeblabs) {
          Object.assign(nextWeblabs, group.disabledWeblabs);
        }
      }
      if (masterEnabled && hasKft && group.kftIds.length) {
        group.kftIds.forEach((id) => {
          try {
            kft.setFeatureStatus(id, enabled);
          } catch (_) {}
        });
      }
    });

    activeWeblabs = nextWeblabs;
    if (masterEnabled) {
      installWeblabHooks();
      extension.log(`Scribe 2025 features applied (${enabledCount}/${SETTING_ORDER.length} groups enabled)`);
    } else {
      ['Weblab', 'KPPWeblab', 'WeblabDataProvider'].forEach((modName) => {
        ['getAndTriggerWeblabTreatment', 'getWeblabTreatment'].forEach((fnName) => {
          restoreMethod(modName, fnName);
        });
      });
      extension.log('Scribe 2025 mod disabled by master switch (no hooks applied)');
    }
  }

  applySettings();
  const unsubscribe = extension.settings.subscribe(() => {
    applySettings();
  });

  extension.settingsPages.add({
    id: 'features',
    title: 'Scribe 2025 Features',
    parent: 'mod-manager:mods',
    component: Scribe2025Settings
  });

  extension.onDispose(() => {
    unsubscribe();
    originals.forEach((orig, key) => {
      const dot = key.indexOf('.');
      const mod = NativeModules[key.slice(0, dot)];
      if (mod) {
        try {
          mod[key.slice(dot + 1)] = orig;
        } catch (_) {}
      }
    });
  });
}
