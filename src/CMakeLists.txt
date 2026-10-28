add_executable(opa main.cpp)

add_library(
  opa-lib STATIC
  app/main_window.h
  app/main_window.cpp
  database/database.h
  database/database.cpp
  database/schema.h
  database/person/person_sex.h
  database/person/person_sex.cpp
  database/person/person_entities.h
  database/person/person_repository.h
  database/person/person_repository.cpp
  ui/person/person_display_model.h
  ui/person/person_display_model.cpp
  ui/family/family_create_dialog_person_model.h
  ui/family/family_create_dialog_person_model.cpp
  database/name/name_entities.h
  database/name/name_repository.h
  database/name/name_repository.cpp
  ui/person/detail/person_name_tab_model.h
  ui/person/detail/person_name_tab_model.cpp
  database/event/event_entities.h
  database/event/event_repository.h
  database/event/event_repository.cpp
  ui/person/detail/person_event_tab_model.h
  ui/person/detail/person_event_tab_model.cpp
  ui/event/event_editor_dialog_types_model.h
  ui/event/event_editor_dialog_types_model.cpp
  ui/event/event_roles_model.h
  ui/event/event_roles_model.cpp
  ui/event/event_list_model.h
  ui/event/event_list_model.cpp
  database/family/family_entities.h
  database/family/family_repository.h
  database/family/family_repository.cpp
  ui/family/family_tree_window_ancestor_model.h
  ui/family/family_tree_window_ancestor_model.cpp
  ui/person/detail/person_family_tab_parents_model.h
  ui/person/detail/person_family_tab_parents_model.cpp
  ui/person/detail/person_family_tab_members_model.h
  ui/person/detail/person_family_tab_members_model.cpp
  ui/family/family_list_dock_model.h
  ui/family/family_list_dock_model.cpp
  ui/family/family_list_dock.h
  ui/family/family_list_dock.cpp
  database/media/media_entities.h
  ui/media/media_list_model.h
  ui/media/media_list_model.cpp
  database/media/media_repository.h
  database/media/media_repository.cpp
  database/media/media_service.h
  database/media/media_service.cpp
  database/source/source_entities.h
  database/source/source_repository.h
  database/source/source_repository.cpp
  ui/source/source_tree_model.h
  ui/source/source_tree_model.cpp
  database/location/location_entities.h
  database/location/location_repository.h
  database/location/location_repository.cpp
  ui/location/location_list_model.h
  ui/location/location_list_model.cpp
  ui/event/event_editor_dialog_location_paths_model.h
  ui/event/event_editor_dialog_location_paths_model.cpp
  database/location/location_types.h
  database/event/event_types.h
  database/event/event_types.cpp
  ui/person/detail/person_detail_view.h
  ui/person/detail/person_detail_view.cpp
  ui/name/name_editor_dialog.h
  ui/name/name_editor_dialog.cpp
  utils/multi_filter_proxy_model.h
  utils/multi_filter_proxy_model.cpp
  database/name/names.h
  database/name/names.cpp
  widgets/formatted_identifier_delegate.h
  widgets/formatted_identifier_delegate.cpp
  ui/person/detail/person_name_tab.h
  ui/person/detail/person_name_tab.cpp
  dates/genealogical_date.h
  dates/genealogical_date.cpp
  dates/date_columns.h
  ui/date/genealogical_date_editor_dialog.h
  ui/date/genealogical_date_editor_dialog.cpp
  dates/date_parser.h
  dates/date_parser.cpp
  dates/date_formatter.h
  dates/date_formatter.cpp
  dates/date_vocabulary.h
  dates/date_vocabulary.cpp
  dates/date_fields.h
  dates/date_fields.cpp
  widgets/hint_label.h
  widgets/hint_label.cpp
  widgets/form_spacing.h
  widgets/form_spacing.cpp
  ui/date/year_spin_box.h
  ui/date/year_spin_box.cpp
  ui/date/genealogical_date_edit.h
  ui/date/genealogical_date_edit.cpp
  ui/person/detail/person_event_tab.h
  ui/person/detail/person_event_tab.cpp
  utils/read_only_proxy_model.h
  utils/read_only_proxy_model.cpp
  widgets/builtin_text_translating_delegate.h
  widgets/builtin_text_translating_delegate.cpp
  ui/location/location_management_window.h
  ui/location/location_management_window.cpp
  ui/event/event_editor_dialog.h
  ui/event/event_editor_dialog.cpp
  ui/event/event_participants_widget.h
  ui/event/event_participants_widget.cpp
  ui/person/person_label.h
  ui/person/person_label.cpp
  ui/location/location_editor_dialog.h
  ui/location/location_editor_dialog.cpp
  ui/location/location_editor_dialog.ui
  app/type_translations_dialog.h
  app/type_translations_dialog.cpp
  app/type_translations_dialog.ui
  app/welcome_view.h
  app/welcome_view.cpp
  app/welcome_view_recent_items_model.h
  app/welcome_view_recent_items_model.cpp
  ui/reference_chooser.h
  ui/reference_chooser.cpp
  ui/event/event_chooser.h
  ui/event/event_chooser.cpp
  widgets/placeholder_widget.h
  widgets/placeholder_widget.cpp
  app/person_placeholder_widget.h
  app/person_placeholder_widget.cpp
  ui/note/note_editor_dialog.h
  ui/note/note_editor_dialog.cpp
  ui/person/detail/person_family_tab.cpp
  ui/person/detail/person_family_tab.h
  ui/person/detail/person_media_tab.h
  ui/person/detail/person_media_tab.cpp
  model/model_utils.cpp
  model/model_utils.h
  utils/enum_utils.h
  ui/family/family_tree_window.cpp
  ui/family/family_tree_window.h
  ui/family/family_tree_window_graph_model.cpp
  ui/family/family_tree_window_graph_model.h
  ui/editor_dialog.cpp
  ui/editor_dialog.h
  ui/person/person_create_dialog.cpp
  ui/person/person_create_dialog.h
  ui/family/family_create_dialog.cpp
  ui/family/family_create_dialog.h
  ui/source/source_editor_dialog.h
  ui/source/source_editor_dialog.cpp
  ui/person/person_chooser.cpp
  ui/person/person_chooser.h
  ui/person/person_list_dock.cpp
  ui/person/person_list_dock.h
  ui/source/source_list_dock.cpp
  ui/source/source_list_dock.h
  ui/source/source_chooser.cpp
  ui/source/source_chooser.h
  ui/location/location_chooser.cpp
  ui/media/media_chooser.h
  ui/media/media_chooser.cpp
  ui/location/location_chooser.h
  ui/media/media_list_widget.h
  ui/media/media_list_widget.cpp
  ui/media/media_editor_dialog.h
  ui/media/media_editor_dialog.cpp
  ui/media/media_list_dock.h
  ui/media/media_list_dock.cpp
  ui/source/citation_list_widget.h
  ui/source/citation_list_widget.cpp
  utils/pending_list.h
  widgets/rich_text_plain_delegate.cpp
  widgets/rich_text_plain_delegate.h
  database/query_helper.h
  database/query_helper.cpp
  model/object_table_model.h
  database/data_event_broker.h
  database/data_event_broker.cpp
  database/base_repository.h
  database/query_utils.h
  ui/family/family_create_dialog_person_model.cpp
  database/event/event_roles.h
  database/event/event_roles.cpp
  ui/source/source.h
  utils/keychain_keys.h
  ai/ai_service.h
  ai/ai_service.cpp
  ai/claude_ai_service.h
  ai/claude_ai_service.cpp
  ai/local_ai_service.h
  ai/openai_compatible_service.h
  ai/openai_compatible_service.cpp
  app/ai_settings_widget.h
  app/ai_settings_widget.cpp
  ai/utils.cpp
  ai/utils.h
  utils/async.h
  import/gramps_xml.cpp
  import/gramps_xml.h
  import/import_wizard.cpp
  import/import_wizard.h
  utils/resource_exception.h
  ui/name/name_origins_model.cpp
  ui/name/name_origins_model.h
  model/distinct_string_model.h
  model/distinct_string_model.cpp
  ui/event/event_editor_dialog_types_model.cpp
  ui/event/event_editor_dialog_types_model.h
  ui/event/event_roles_model.cpp
  ui/event/event_roles_model.h
  ui/location/location_editor_dialog_types_model.cpp
  ui/location/location_editor_dialog_types_model.h
  ui/source/source_editor_dialog_types_model.cpp
  ui/source/source_editor_dialog_types_model.h
  model/object_tree_model.h
  model/base_object_model.h
  ui/event/life_event_formatter.cpp
  ui/event/life_event_formatter.h
  utils/overloaded.h
  ui/source/source_list_model.h
  ui/source/source_list_model.cpp
  ui/location/location_tree_model.h
  ui/location/location_tree_model.cpp
  dates/genealogical_calendar.cpp
  dates/genealogical_calendar.h
  dates/qt_calendar_wrapper.cpp
  dates/qt_calendar_wrapper.h
  dates/french_republican_calendar.cpp
  dates/french_republican_calendar.h
  dates/date_point.cpp
  dates/date_point.h)

target_compile_features(opa-lib PUBLIC cxx_std_23)

ecm_qt_declare_logging_category(
  opa-lib
  HEADER logging.h
  IDENTIFIER OPA
  CATEGORY_NAME "opa"
  DESCRIPTION "Default log for the application."
  EXPORT Opa)

ecm_qt_export_logging_category(
  IDENTIFIER "OPA_SQL"
  CATEGORY_NAME "opa.sql"
  DESCRIPTION "Opa SQL log"
  EXPORT Opa)

ecm_qt_install_logging_categories(
  EXPORT Opa
  FILE opa.categories
  DESTINATION "${KDE_INSTALL_LOGGINGCATEGORIESDIR}")

target_link_libraries(opa PRIVATE opa-lib)

kconfig_add_kcfg_files(opa-lib app/opaSettings.kcfgc)
# ki18n_wrap_ui(opa app/settings.ui ui/person/detail/person_detail_view.ui )
# Translate the strings of these forms through KI18n instead of Qt's tr(). The
# macro keeps AUTOUIC away from them.
ki18n_wrap_ui(opa-lib ui/date/genealogical_date_editor_dialog.ui
              ui/event/event_editor_dialog.ui)

target_link_libraries(
  opa-lib
  PUBLIC KF6::CoreAddons
         KF6::I18n
         KF6::XmlGui
         KF6::ConfigWidgets
         KF6::DBusAddons
         KF6::Crash
         KF6::IconThemes
         KF6::ItemModels
         KF6::KIOCore
         KF6::KIOFileWidgets
         KF6::KIOWidgets
         KF6::TextWidgets
         KF6::WidgetsAddons
         Qt6::Widgets
         Qt6::Sql
         Qt6::Quick
         Qt6::QuickControls2
         Qt6::QuickWidgets
         Qt6::Network
         Qt6::Pdf
         Qt6::PdfWidgets
         Qt6::Concurrent
         SQLite3::SQLite3
         QtNodes::QtNodes
         KDAB::kddockwidgets
         qt6keychain
         QCoro::Core
         QCoro::Network
         QCoro::DBus
         LibXml2::LibXml2)

qt_add_resources(
  opa-lib "opa-database"
  PREFIX "/"
  BASE "database"
  FILES database/schema.sql database/seed.sql)

qt_add_resources(
  opa-lib "opa-schemas"
  PREFIX "/"
  BASE "import"
  FILES import/schema/grampsxml-1.7.2.rng)

install(TARGETS opa ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(PROGRAMS org.example.opa.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES org.example.opa.appdata.xml
        DESTINATION ${KDE_INSTALL_METAINFODIR})
qt_add_resources(
  opa "opa_ui"
  PREFIX /kxmlgui5/opa
  FILES opaui.rc)

# cmake-format: off
# @formatter:off
if(DEFINED CMAKE_CXX_CLANG_TIDY)
# Prevent generated from reporting errors with clang-tidy.
file(WRITE "${CMAKE_BINARY_DIR}/.clang-tidy" "
---
Checks: '-*,llvm-twine-local'
...
")
endif()
# @formatter:on
# cmake-format: on
