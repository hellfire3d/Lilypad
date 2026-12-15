find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets OpenGLWidgets)
set(orb "${CMAKE_BINARY_DIR}/_deps/openrbx")
add_library(studio_widgets STATIC
    "${orb}/Dialog.cpp"
    "${orb}/SplitterPane.cpp"
    "${orb}/ReportControl.cpp"
    "${orb}/StudioQuadric.cpp"
    "${orb}/StudioGrid.cpp"
    "${orb}/SystemColorDialog.cpp"
    "${orb}/Resources.cpp"
    "${orb}/ImageManager.cpp"
    "${orb}/TreeWidget.cpp"
    "${orb}/WhidbeyStyle.cpp"
    "${orb}/PaneCaption.cpp"
    "${orb}/WorkspaceTabButtons.cpp"
    "${orb}/NativeWindow.cpp")
target_compile_features(studio_widgets PUBLIC cxx_std_20)
target_include_directories(studio_widgets PUBLIC "${orb}")
target_include_directories(studio_widgets PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(studio_widgets PUBLIC UNICODE _UNICODE NOMINMAX)
target_link_libraries(studio_widgets PUBLIC Qt6::Widgets dwmapi uxtheme comdlg32)
add_executable(LilypadStudio WIN32
    main.cpp studio.cpp play_fullscreen.cpp settings.cpp explorer.cpp object_properties.cpp inspector.cpp insert.cpp script.cpp viewport.cpp install.cpp
    lua_editor.cpp script_find.cpp level_picker.cpp model_browser.cpp model_preview.cpp references.cpp texture_editor.cpp texture_frames.cpp
    uv_editor.cpp uv_canvas.cpp texture_playback.cpp blend_mask.cpp mask_file.cpp
    grid_editor.cpp grid_canvas.cpp grid_input.cpp grid_dock.cpp grid_insert.cpp grid_tiles.cpp grid_draw.cpp
    selection.cpp geometry_tools.cpp geometry_properties.cpp materials.cpp drag.cpp handle_mesh.cpp grid_snap.cpp
    extrusion.cpp camera_edit.cpp editor_camera.cpp camera_navigation.cpp routes.cpp path_edit.cpp icons.cpp history.cpp material_browser.cpp collision_tools.cpp
    mesh_properties.cpp action_choices.cpp entity_tools.cpp entity_view.cpp entity_selection.cpp speakers.cpp zone_tools.cpp local_points.cpp world_offsets.cpp
    path_points.cpp path_point_view.cpp path_api.cpp route_preview.cpp visual_properties.cpp gui_dimension_field.cpp flag_properties.cpp
    tree_change.cpp tree_move.cpp explorer_drag.cpp tree_actions.cpp object_browser.cpp scripting_api.cpp)
target_link_libraries(LilypadStudio PRIVATE scene studio_widgets Qt6::OpenGLWidgets)
file(GLOB command_icons "${orb}/res/*_16*.png")
file(GLOB silk_icons CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/silk/*.png")
qt_add_resources(LilypadStudio "silk_art" PREFIX "/" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${silk_icons})
qt_add_resources(LilypadStudio "studio_art" PREFIX "/" BASE "${orb}"
    FILES ${command_icons} "${orb}/res/bitmap_137.bmp" "${orb}/res/bitmap_135.bmp" "${orb}/res/bitmap_145.bmp"
          "${orb}/res/bitmap_196.bmp" "${orb}/res/png_133.png")
add_dependencies(LilypadStudio Lilypad content)
add_custom_command(TARGET LilypadStudio POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${orb}/LICENSE" "${stage}/OpenRBX-LICENSE"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/silk/CREDITS.txt" "${stage}/Silk-CREDITS.txt"
    COMMAND "${QT_BIN}/windeployqt.exe" --release --no-translations --no-compiler-runtime --no-opengl-sw --no-system-d3d-compiler "$<TARGET_FILE:LilypadStudio>"
    VERBATIM)
get_filename_component(MINGW_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
if(MINGW)
    foreach(dll IN ITEMS libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
        add_custom_command(TARGET LilypadStudio POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${MINGW_BIN}/${dll}" "${stage}" VERBATIM)
    endforeach()
endif()
