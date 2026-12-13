add_executable(annotated_reflect A_annotated_reflect.cpp)
add_executable(method_list_entt B_method_list_entt.cpp)
add_executable(entt_fields C_entt_fields.cpp)

foreach(target annotated_reflect method_list_entt entt_fields)
  target_link_libraries(${target} PRIVATE
    af_reflect
    EnTT::EnTT
    af_common_options
    af_no_exceptions
    archforge::engine
  )
endforeach()
