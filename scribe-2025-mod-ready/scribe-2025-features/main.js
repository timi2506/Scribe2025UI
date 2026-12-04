KPPMods.define("scribe-2025-features", function (__kppmods_api__) {
  var React = KPPMods.stock("react");

  var useState = React.useState;

  var FEATURE_GROUPS = {
    cloudDrive: {
      title: 'Google Drive, OneDrive & Workspace',
      description:
        'Enable Google Drive, Microsoft OneDrive, OneNote, Outlook, and Add to Workspace.',
      truePredicates: [
        ['DeviceFeatureDataProvider', 'is3PCloudDriveIntegrationEnabledOnDevice'],
        ['DeviceFeatureDataProvider', 'isKindlePlannerEnabledOnDevice'],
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
        KINDLE_FEATURE_1442062: 'T1',
        KINDLE_FEATURE_1421422: 'T1',
        KINDLE_EINK_ADDTOWORKSPACE_1433941: 'T1',
        KINDLE_FEATURE_1288807: 'T1',
        KINDLE_FEATURE_1345325: 'T1',
        KINDLE_EINK_ONEDRIVE_FILTER_1357613: 'T1',
        KINDLE_FEATURE_1416438: 'T1',
        KINDLE_ASSET_PICKER_SEARCH_1438710: 'T1'
      },
      kftIds: [0x11, 0x21, 0x29, 0x5e, 0x64, 0x67, 0x70, 0x71, 0x72, 0x82, 0x94],
      kftIds5203: [0x11, 0x21, 0x28, 0x5e, 0x64, 0x76, 0x77, 0x84, 0x9a]
    },
    scribeAI: {
      title: 'Scribe AI & Notebook Insights',
      description:
        'Enable Scribe AI handwriting refinement, Auto-refine handwriting, summarization, AI templates, and Notebook Insights Q&A.',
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
        KINDLE_FEATURE_AI_TEMPLATES_1371812: 'T1',
        KINDLE_NOTEBOOK_REFINE_TEXT_FEATURE_1454329: 'T1'
      },
      kftIds: [0x52],
      kftIds5203: [0x52, 0x86]
    },
    carafeUI: {
      title: '2025 Carafe Sidebar & Scribe UI',
      description:
        'Enable the 2025 Carafe left sidebar, swipe-up navigation & Task Switcher, GPC template picker, Launchpad, and Chrome UI.',
      truePredicates: [
        ['KPPExportDataProvider', 'isGPCDevice'],
        ['KPPChromeDataProvider', 'isGPC'],
        ['KPPChromeDataProvider', 'isCarafeNavigationEnabled'],
        ['QuickSettingsDataProvider', 'isCarafeNavigationEnabled'],
        ['PlatformUtil', 'IsGPCDeviceType'],
        ['LaunchpadDataProvider', 'IsGPCDevice'],
        ['LaunchpadDataProvider', 'IsEnabled'],
        ['NotebookDataProvider', 'isGPCNotebookTemplatePickerEnabled'],
        ['TutorialDataProvider', 'isCarafeEnabled'],
        ['TutorialDataProvider', 'isSwipeUpEnabled'],
        ['TutorialDataProvider', 'isTaskSwitcherEnabled']
      ],
      falsePredicates: [
        ['KPPExportDataProvider', 'isOGDevice'],
        ['PlatformUtil', 'isOGDevice']
      ],
      weblabs: {
        KINDLE_EINK_NOTEBOOK_METADATA_SYNC_1418293: 'T1',
        KINDLE_FEATURE_1399946: 'T1',
        KINDLE_FEATURE_1414045: 'T1',
        KINDLE_FEATURE_1466823: 'T1',
        KINDLE_EINK_LP_1441021: 'T1'
      },
      kftIds: [0x16, 0x1d, 0x1e, 0x28, 0x31, 0x35, 0x3d, 0x4e, 0x62, 0x66, 0x85],
      kftIds5203: [0x16, 0x1d, 0x1e, 0x27, 0x30, 0x34, 0x3c, 0x62, 0x66, 0x7a, 0x83, 0x87, 0x8e, 0x9f, 0xa3]
    },
    activeCanvas: {
      title: 'Active Canvas & Margin Expansion',
      description:
        'Write directly on book images, expand margins, auto-neaten PDF annotations, Smart Zoom, and use handwritten sticky notes.',
      truePredicates: [],
      falsePredicates: [],
      weblabs: {
        KINDLE_FEATURE_1340932: 'T1',
        KINDLE_FEATURE_1389813: 'T1',
        KINDLE_FEATURE_1427585: 'T1',
        KINDLE_FEATURE_1459697: 'T1',
        KINDLE_YJOP_SMARTZOOM_EINK_1460138: 'T1'
      },
      kftIds: [0x22, 0x6f, 0x8a, 0x8c],
      kftIds5203: [0x22, 0x74, 0x8d, 0x8f, 0xa8]
    },
    pdfBlankPageFixes: {
      title: 'PDF Blank Page Swipe-Back Fix',
      description:
        'Route YJOP PDFs through the Blank Page ReadingExperience & AnchorResolver path (disables MultiModalYJOP 0x87 / 0x8a). Turn off if it breaks other PDF features.',
      truePredicates: [],
      falsePredicates: [],
      weblabs: {},
      kftIds: []
    },
    stylusShapes: {
      title: 'Stylus Shapes, Guides & Outlines',
      description:
        'Auto-refine shapes, line angle guides, Lasso CAB V2, Outlines, and page colors.',
      truePredicates: [],
      falsePredicates: [],
      weblabs: {
        KINDLE_FEATURE_1258779: 'T1',
        KINDLE_FEATURE_1438633: 'T1',
        KINDLE_FEATURE_1441721: 'T1',
        NOTEBOOK_NEW_SHAPES_1438534: 'T1',
        KINDLE_FEATURE_1425050: 'T1',
        KINDLE_FEATURE_1383744: 'T1',
        KINDLE_FEATURE_1236033: 'T1'
      },
      kftIds: [0x20, 0x2b, 0x2c, 0x43, 0x5c, 0x63, 0x88, 0x8f],
      kftIds5203: [0x20, 0x2a, 0x2b, 0x42, 0x5c, 0x63, 0x8b, 0x92]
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
        KINDLE_FEATURE_1387068: 'T1',
        KINDLE_FEATURE_1478212: 'T1'
      },
      kftIds: [0x3b, 0x69, 0x6a, 0x6b, 0x6c, 0x74],
      kftIds5203: [0x3a, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x79]
    },
    alexaShare: {
      title: 'Send & Share to Alexa',
      description:
        'Enable Send to Alexa+ and Share with Alexa in notebooks and personal docs.',
      truePredicates: [
        ['KPPExportDataProvider', 'isSendToAlexaEnabled'],
        ['KPPExportDataProvider', 'isShareToAlexaEnabled']
      ],
      falsePredicates: [],
      weblabs: {
        KINDLE_FEATURE_STA_1339206: 'T1',
        KINDLE_FEATURE_STA_STANDALONE_NOTEBOOK_1346625: 'T1',
        KINDLE_FEATURE_SHARE_WITH_ALEXA_1437362: 'T1',
        KINDLE_SHARE_WITH_ALEXA_1476431: 'T1'
      },
      kftIds: [0x5a, 0x5b, 0x97],
      kftIds5203: [0x5a, 0x5b, 0x9d]
    },
    kftMenu: {
      title: 'Kindle Field Test (KFT) Menu',
      description:
        'Show the built-in Kindle Field Test debug menu inside Kindle Settings.',
      truePredicates: [
        ['KPPFieldTestDataProvider', 'isKFTEnabled'],
        ['KPPFieldTestDataProvider', 'isDeviceEnrolled']
      ],
      falsePredicates: [],
      weblabs: {},
      kftIds: []
    },
    notebookTabRearch: {
      title: 'Notebook Tab Rearchitecture',
      description:
        'Enable 2025 NotebookTabRearchitecture (0x0b) & isNotebooksRearchitectureEnabled.',
      truePredicates: [
        ['DeviceFeatureDataProvider', 'isNotebooksRearchitectureEnabled'],
        ['KPPChromeDataProvider', 'isNotebooksRearchitectureEnabled'],
        ['NotebookDataProvider', 'isNotebooksRearchitectureEnabled']
      ],
      falsePredicates: [],
      weblabs: {
        KINDLE_FEATURE_1290437: 'T1',
        NOTEBOOKS_CONTENT_DB_METADATA_MIGRATION_1477092: 'T1'
      },
      disabledWeblabs: {
        KINDLE_FEATURE_1290437: 'C',
        NOTEBOOKS_CONTENT_DB_METADATA_MIGRATION_1477092: 'C'
      },
      kftIds: [0x0b],
      kftIds5203: [0x0b]
    },
    libraryRearchIgnite: {
      title: 'Library Rearchitecture / Ignite',
      description:
        'Enable LibraryRearchitecture (0x49 / 0x48) & AM_IGNITE_LIBRARY_REARCH_* weblabs.',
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
      kftIds: [0x49],
      kftIds5203: [0x48]
    },
    workspaceFastSync: {
      title: 'Workspace FastSync Migration (Exp.)',
      description: 'Enable WorkspaceMigrationToFastSync (0x4b / 0x4a) weblabs.',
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
      kftIds: [0x4b],
      kftIds5203: [0x4a]
    },
    libraryFastSync: {
      title: 'Library FastSync Ereader (Exp.)',
      description: 'Enable LibraryFastSyncEreader (0x4d / 0x4c).',
      truePredicates: [],
      falsePredicates: [],
      weblabs: {},
      kftIds: [0x4d],
      kftIds5203: [0x4c]
    }
  };

  var SETTING_ORDER = [
    ['cloudDrive', true],
    ['scribeAI', true],
    ['carafeUI', true],
    ['alexaShare', true],
    ['activeCanvas', true],
    ['pdfBlankPageFixes', true],
    ['stylusShapes', true],
    ['cogniSearch', true],
    ['kftMenu', false],
    ['notebookTabRearch', true],
    ['libraryRearchIgnite', true],
    ['workspaceFastSync', false],
    ['libraryFastSync', false]
  ];

  function Scribe2025Settings(props) {
    var PageContainer = props.PageContainer;
    var ToggleRow = props.ToggleRow;
    var Separator = props.Separator;
    var NavigationRow = props.NavigationRow;

    var _snap = useState(function () {
      var initial = {};
      var src = __kppmods_api__.settings.snapshot();
      for (var k in src) {
        if (Object.prototype.hasOwnProperty.call(src, k)) initial[k] = src[k];
      }
      return initial;
    });
    var snap = _snap[0];
    var setSnap = _snap[1];
    var _pend = useState(false);
    var pendingReload = _pend[0];
    var setPendingReload = _pend[1];
    var _rel = useState(false);
    var reloading = _rel[0];
    var setReloading = _rel[1];
    var _err = useState(null);
    var error = _err[0];
    var setError = _err[1];

    function toggle(key, defaultVal) {
      if (reloading) return;
      setError(null);
      var current = Object.prototype.hasOwnProperty.call(snap, key) ? !!snap[key] : defaultVal;
      var nextVal = !current;
      var nextSnap = {};
      for (var k in snap) {
        if (Object.prototype.hasOwnProperty.call(snap, k)) nextSnap[k] = snap[k];
      }
      nextSnap[key] = nextVal;
      setSnap(nextSnap);
      setPendingReload(true);
      __kppmods_api__.settings.set(key, nextVal).then(
        function () {},
        function (e) {
          var revertSnap = {};
          for (var rk in nextSnap) {
            if (Object.prototype.hasOwnProperty.call(nextSnap, rk)) revertSnap[rk] = nextSnap[rk];
          }
          revertSnap[key] = current;
          setSnap(revertSnap);
          setError(e && e.message ? e.message : 'Could not save setting');
        }
      );
    }

    function reloadUI() {
      if (reloading) return;
      setReloading(true);
      setError(null);
      __kppmods_api__.exec(
        '[ -f /var/local/kindle-opkg/env ] && . /var/local/kindle-opkg/env; ' +
          'if command -v kppmod >/dev/null 2>&1; then kppmod reload scribe-2025-features; ' +
          'elif [ -x /var/run/eink-sdk/usr/bin/kppmod ]; then /var/run/eink-sdk/usr/bin/kppmod reload scribe-2025-features; ' +
          'else restart kppmainapp; fi; ' +
          '[ -f /etc/upstart/quickstepd.conf ] && restart quickstepd >/dev/null 2>&1 || true',
        { user: 'root', timeout: 30 }
      ).then(
        function () { setReloading(false); },
        function (e) {
          setError(e && e.message ? e.message : 'Could not reload UI');
          setReloading(false);
        }
      );
    }

    var masterEnabled = Object.prototype.hasOwnProperty.call(snap, 'enabled') ? !!snap.enabled : true;

    var children = [
      React.createElement(NavigationRow, {
        key: 'apply-reload',
        widgetId: 'kppmods-scribe2025-apply',
        title: reloading ? 'Reloading UI...' : 'Apply & Reload UI',
        description: pendingReload
          ? 'Changes saved. Tap here to restart KPP and apply native changes.'
          : 'Restart KPP to apply all native and UI changes after toggling features.',
        isShowNavigationIcon: false,
        disabled: reloading,
        onPress: reloadUI
      }),
      React.createElement(Separator, { key: 'sep-top' }),
      React.createElement(ToggleRow, {
        key: 'enabled',
        widgetId: 'kppmods-scribe2025-enabled',
        title: 'Enable Scribe 2025 Mod',
        description: 'Master switch. When OFF, the mod modifies nothing (tap Apply & Reload UI).',
        currentState: masterEnabled,
        disabled: reloading,
        onPress: function () { toggle('enabled', true); }
      })
    ];
    for (var i = 0; i < SETTING_ORDER.length; i++) {
      (function (idx) {
        var key = SETTING_ORDER[idx][0];
        var defVal = SETTING_ORDER[idx][1];
        var group = FEATURE_GROUPS[key];
        var current = Object.prototype.hasOwnProperty.call(snap, key) ? !!snap[key] : defVal;
        children.push(React.createElement(Separator, { key: 'sep-' + key }));
        children.push(
          React.createElement(ToggleRow, {
            key: key,
            widgetId: 'kppmods-scribe2025-' + key,
            title: group.title,
            description: group.description,
            currentState: current,
            disabled: reloading || !masterEnabled,
            onPress: function () { toggle(key, defVal); }
          })
        );
      })(i);
    }
    if (error) {
      children.push(
        React.createElement(NavigationRow, {
          key: 'err',
          title: 'Could not save setting',
          description: error,
          isShowNavigationIcon: false
        })
      );
    }
    return React.createElement(PageContainer, null, children);
  }

  function activate(extension) {
    var RN = extension.RN;
    var NativeModules = (RN && RN.NativeModules) || {};
    var originals = {};
    var activeWeblabs = {};

    function getOriginal(moduleName, methodName) {
      var mod = NativeModules[moduleName];
      if (!mod || typeof mod[methodName] !== 'function') return null;
      var key = moduleName + '.' + methodName;
      if (!Object.prototype.hasOwnProperty.call(originals, key)) {
        originals[key] = mod[methodName];
      }
      return { mod: mod, orig: originals[key] };
    }

    function setMethod(moduleName, methodName, fn) {
      var entry = getOriginal(moduleName, methodName);
      if (!entry) return false;
      try {
        entry.mod[methodName] = fn;
        return entry.mod[methodName] === fn;
      } catch (e) {
        return false;
      }
    }

    function restoreMethod(moduleName, methodName) {
      var entry = getOriginal(moduleName, methodName);
      if (!entry) return;
      try {
        entry.mod[methodName] = entry.orig;
      } catch (e) {}
    }

    function installWeblabHooks() {
      var weblabMods = ['Weblab', 'KPPWeblab', 'WeblabDataProvider'];
      var weblabFns = ['getAndTriggerWeblabTreatment', 'getWeblabTreatment'];
      for (var m = 0; m < weblabMods.length; m++) {
        for (var f = 0; f < weblabFns.length; f++) {
          (function (modName, fnName) {
            var entry = getOriginal(modName, fnName);
            if (!entry) return;
            var boundOrig = entry.orig.bind(entry.mod);
            setMethod(modName, fnName, function (weblabName) {
              if (weblabName && Object.prototype.hasOwnProperty.call(activeWeblabs, weblabName)) {
                return activeWeblabs[weblabName];
              }
              return boundOrig.apply(null, Array.prototype.slice.call(arguments));
            });
          })(weblabMods[m], weblabFns[f]);
        }
      }
    }

    function copyInto(target, src) {
      if (!src) return;
      for (var k in src) {
        if (Object.prototype.hasOwnProperty.call(src, k)) {
          target[k] = src[k];
        }
      }
    }

    function applySettings() {
      var fw = typeof extension.firmware === 'string' ? extension.firmware : '';
      var is5203 = fw.indexOf('5.20.3') === 0;
      var masterEnabled = !!extension.settings.get('enabled', true);
      var nextWeblabs = {};
      var kft = NativeModules.KPPFieldTestDataProvider;
      var hasKft =
        kft && typeof kft.setEnrollmentStatus === 'function' && typeof kft.setFeatureStatus === 'function';
      if (masterEnabled && hasKft) {
        try { kft.setEnrollmentStatus(true); } catch (e) {}
      }

      var enabledCount = 0;
      for (var i = 0; i < SETTING_ORDER.length; i++) {
        var key = SETTING_ORDER[i][0];
        var defVal = SETTING_ORDER[i][1];
        var enabled = masterEnabled && !!extension.settings.get(key, defVal);
        var group = FEATURE_GROUPS[key];
        if (enabled) {
          enabledCount++;
          for (var t = 0; t < group.truePredicates.length; t++) {
            setMethod(group.truePredicates[t][0], group.truePredicates[t][1], function () { return true; });
          }
          for (var fl = 0; fl < group.falsePredicates.length; fl++) {
            setMethod(group.falsePredicates[fl][0], group.falsePredicates[fl][1], function () { return false; });
          }
          copyInto(nextWeblabs, group.weblabs);
        } else {
          if (masterEnabled && key === 'kftMenu') {
            for (var ft = 0; ft < group.truePredicates.length; ft++) {
              setMethod(group.truePredicates[ft][0], group.truePredicates[ft][1], function () { return false; });
            }
          } else {
            for (var rt = 0; rt < group.truePredicates.length; rt++) {
              restoreMethod(group.truePredicates[rt][0], group.truePredicates[rt][1]);
            }
          }
          for (var rf = 0; rf < group.falsePredicates.length; rf++) {
            restoreMethod(group.falsePredicates[rf][0], group.falsePredicates[rf][1]);
          }
          if (masterEnabled) {
            copyInto(nextWeblabs, group.disabledWeblabs);
          }
        }
        var ids = is5203 && group.kftIds5203 ? group.kftIds5203 : group.kftIds;
        if (masterEnabled && hasKft && ids.length) {
          for (var k = 0; k < ids.length; k++) {
            try { kft.setFeatureStatus(ids[k], enabled); } catch (e) {}
          }
        }
      }

      if (masterEnabled && hasKft) {
        var activeCanvasEnabled = !!extension.settings.get('activeCanvas', true);
        var pdfBlankPageFixesEnabled = !!extension.settings.get('pdfBlankPageFixes', true);
        var multiModalId = is5203 ? 0x8a : 0x87;
        try { kft.setFeatureStatus(multiModalId, activeCanvasEnabled && !pdfBlankPageFixesEnabled); } catch (e) {}
      }

      activeWeblabs = nextWeblabs;
      if (masterEnabled) {
        installWeblabHooks();
        extension.log(
          'Scribe 2025 features applied (' +
            enabledCount +
            '/' +
            SETTING_ORDER.length +
            ' groups enabled, fw=' +
            (fw || 'unknown') +
            ')'
        );
      } else {
        var weblabMods = ['Weblab', 'KPPWeblab', 'WeblabDataProvider'];
        var weblabFns = ['getAndTriggerWeblabTreatment', 'getWeblabTreatment'];
        for (var m = 0; m < weblabMods.length; m++) {
          for (var f = 0; f < weblabFns.length; f++) {
            restoreMethod(weblabMods[m], weblabFns[f]);
          }
        }
        extension.log('Scribe 2025 mod disabled by master switch (no hooks applied)');
      }
    }

    applySettings();
    var unsubscribe = extension.settings.subscribe(function () {
      applySettings();
    });

    extension.settingsPages.add({
      id: 'features',
      title: 'Scribe 2025 Features',
      parent: 'mod-manager:mods',
      component: Scribe2025Settings
    });

    extension.onDispose(function () {
      unsubscribe();
      for (var key in originals) {
        if (Object.prototype.hasOwnProperty.call(originals, key)) {
          var dot = key.indexOf('.');
          var mod = NativeModules[key.slice(0, dot)];
          if (mod) {
            try { mod[key.slice(dot + 1)] = originals[key]; } catch (e) {}
          }
        }
      }
    });
  }

  return activate(__kppmods_api__);
});
