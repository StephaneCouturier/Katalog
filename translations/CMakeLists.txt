# Shared translations: the .ts files, and the targets that update and compile them.
#
# The targets run Qt's lupdate and lrelease directly rather than through
# qt6_add_translations(), which is tied to an executable. They are therefore available
# in every build, whichever variant is enabled:
#   translations_lupdate    update the .ts files from the source code
#   translations_lrelease   compile the .ts files to .qm, in the build folder
#   translations_copy       compile, then copy the .qm files here, where they are committed
#
# qt_quick/translations.qrc embeds the .qm files of this folder.

# K3 QML files — included in lupdate scan so qsTr() strings land in the shared .ts files.
# qt_quick/main.cpp is also scanned: it builds KAboutData with translatable strings
# via QCoreApplication::translate("Main", …) that lupdate must capture into the Main context.
set(K3_QML_FILES
    ${CMAKE_SOURCE_DIR}/qt_quick/main.cpp
    # K3 C++ sources that build user-visible strings with tr() (status/progress
    # messages, error dialogs). Scanned so those strings land in the shared .ts
    # files under their class context (AppManager, DeviceListModel).
    ${CMAKE_SOURCE_DIR}/qt_quick/appmanager.cpp
    ${CMAKE_SOURCE_DIR}/qt_quick/adapters/devicelistmodel.cpp
    ${CMAKE_SOURCE_DIR}/qt_quick/adapters/devicetablemodel.cpp
    ${CMAKE_SOURCE_DIR}/qt_quick/Main.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageSearchForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageSearchResultsForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/DeviceIdentity.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/IconButton.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/ComboBoxFitted.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/ScrollablePageFitted.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageSelectionDelegate.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageSelectionView.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageSettings.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageDevicesView.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageDevicesViewDelegate.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageCreateForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/DeviceTreeComboBox.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/SearchTermList.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/MetadataDialog.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/OperationQueueView.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageDeviceEditForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageBackupForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageBackupMappingForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageBackupPreviewForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageExploreFiles.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageExploreFolders.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageStatisticsForm.qml
    ${CMAKE_SOURCE_DIR}/qt_quick/PageTagsForm.qml
)

# Core library C++ sources — scanned so user-visible strings built in core
# (progress/status messages via QCoreApplication::translate("MainWindow", …),
# e.g. StatusBarMessageBuilder / *ProgressManager) land in the shared .ts files.
# Without this, those strings are marked vanished by lupdate and show in English.
file(GLOB CORE_TR_SOURCES
    ${CMAKE_SOURCE_DIR}/core/*.cpp
    ${CMAKE_SOURCE_DIR}/core/*.h
)

# Katalog 2 sources, scanned until qt_widgets/ is removed (issue #869)
file(GLOB K2_TR_SOURCES
    ${CMAKE_SOURCE_DIR}/qt_widgets/*.cpp
    ${CMAKE_SOURCE_DIR}/qt_widgets/*.h
    ${CMAKE_SOURCE_DIR}/qt_widgets/*.ui
    ${CMAKE_SOURCE_DIR}/qt_widgets/widgets/*.cpp
    ${CMAKE_SOURCE_DIR}/qt_widgets/widgets/*.h
)

set(TS_FILES
    ${CMAKE_SOURCE_DIR}/translations/Katalog_bg_BG.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_cs_CZ.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_da_DK.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_de_DE.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_en_US.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_el_GR.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_es_ES.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_et_EE.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_fr_FR.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_fi_FI.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_hi_IN.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_hu_HU.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_it_IT.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_ja_JP.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_lt_LT.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_lv_LV.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_nl_NL.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_nb_NO.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_pl_PL.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_pt_PT.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_ro_RO.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_sv_SE.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_zh_CN.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_sk_SK.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_sl_SI.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_sr_RS.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_uk_UA.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_hr_HR.ts
    ${CMAKE_SOURCE_DIR}/translations/Katalog_id_ID.ts
)

add_custom_target(translations_lupdate
    COMMAND Qt6::lupdate -extensions cpp,h,ui,qml -locations relative
            ${K2_TR_SOURCES} ${K3_QML_FILES} ${CORE_TR_SOURCES} -ts ${TS_FILES}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Updating the translation source files (.ts)"
    VERBATIM
)

set(QM_FILES)
foreach(ts_file ${TS_FILES})
    get_filename_component(ts_name ${ts_file} NAME_WE)
    set(qm_file ${CMAKE_CURRENT_BINARY_DIR}/${ts_name}.qm)
    add_custom_command(OUTPUT ${qm_file}
        COMMAND Qt6::lrelease -compress -nounfinished ${ts_file} -qm ${qm_file}
        DEPENDS ${ts_file}
        COMMENT "Compiling ${ts_name}.qm"
        VERBATIM
    )
    list(APPEND QM_FILES ${qm_file})
endforeach()

add_custom_target(translations_lrelease DEPENDS ${QM_FILES})

add_custom_target(translations_copy
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${QM_FILES} ${CMAKE_CURRENT_SOURCE_DIR}
    DEPENDS ${QM_FILES}
    COMMENT "Copying the compiled translations (.qm) to translations/"
    VERBATIM
)
