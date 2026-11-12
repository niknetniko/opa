enable_testing()

ecm_add_tests(
  async_test.cpp
  database.cpp
  genealogical_date.cpp
  date_fields_test.cpp
  genealogical_calendar_test.cpp
  date_point_test.cpp
  model_utils_find_source_model_of_type.cpp
  person_family_pane_test.cpp
  date_formatter_test.cpp
  family_tree_window_ancestor_model_test.cpp
  person_repository_test.cpp
  name_repository_test.cpp
  event_repository_test.cpp
  event_editor_dialog_test.cpp
  family_repository_test.cpp
  family_editing_test.cpp
  family_overview_test.cpp
  family_list_dock_model_test.cpp
  source_repository_test.cpp
  location_repository_test.cpp
  pending_list_test.cpp
  object_table_model_test.cpp
  object_tree_model_test.cpp
  object_view_state_saver_test.cpp
  person_event_tab_model_test.cpp
  person_event_tab_test.cpp
  person_name_tab_test.cpp
  person_name_tab_model_test.cpp
  list_sidebar_test.cpp
  enum_utils_test.cpp
  event_types_test.cpp
  transaction_batching_test.cpp
  openai_compatible_service_test.cpp
  LINK_LIBRARIES opa-lib Qt::Test)

ecm_add_test(gramps_xml_test.cpp LINK_LIBRARIES opa-lib Qt::Test)
target_compile_definitions(
  gramps_xml_test PRIVATE QTEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

ecm_add_test(gramps_import_media_test.cpp LINK_LIBRARIES opa-lib Qt::Test)
ecm_add_test(gramps_import_repositories_test.cpp LINK_LIBRARIES opa-lib
             Qt::Test)
ecm_add_test(gramps_import_locations_test.cpp LINK_LIBRARIES opa-lib Qt::Test)
