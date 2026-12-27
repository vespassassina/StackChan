cmake_minimum_required(VERSION 3.16)

project(stackchan_firmware_tests LANGUAGES CXX)

enable_testing()

add_executable(motion_math_test
    motion_math_test.cpp
    ../main/stackchan/motion/motion_math.cpp
)

target_include_directories(motion_math_test PRIVATE
    ../main
)

target_compile_features(motion_math_test PRIVATE cxx_std_17)

add_test(NAME motion_math_test COMMAND $<TARGET_FILE:motion_math_test>)

add_executable(reply_audio_metrics_test reply_audio_metrics_test.cpp)
target_include_directories(reply_audio_metrics_test PRIVATE ../main)
target_compile_features(reply_audio_metrics_test PRIVATE cxx_std_17)
add_test(NAME reply_audio_metrics_test COMMAND $<TARGET_FILE:reply_audio_metrics_test>)

add_executable(gesture_steps_test
    gesture_steps_test.cpp
    ../main/stackchan/motion/gesture_steps.cpp
)
target_include_directories(gesture_steps_test PRIVATE ../main)
target_compile_features(gesture_steps_test PRIVATE cxx_std_17)
add_test(NAME gesture_steps_test COMMAND $<TARGET_FILE:gesture_steps_test>)

add_executable(imu_pose_test
    imu_pose_test.cpp
    ../main/stackchan/motion/gesture_steps.cpp
    ../main/stackchan/motion/imu_pose.cpp
)
target_include_directories(imu_pose_test PRIVATE ../main)
target_compile_features(imu_pose_test PRIVATE cxx_std_17)
add_test(NAME imu_pose_test COMMAND $<TARGET_FILE:imu_pose_test>)

add_executable(night_mode_test
    night_mode_test.cpp
    ../main/stackchan/motion/night_mode.cpp
)
target_include_directories(night_mode_test PRIVATE ../main)
target_compile_features(night_mode_test PRIVATE cxx_std_17)
add_test(NAME night_mode_test COMMAND $<TARGET_FILE:night_mode_test>)

add_executable(pomodoro_test
    pomodoro_test.cpp
    ../main/stackchan/cards/pomodoro.cpp
)
target_include_directories(pomodoro_test PRIVATE ../main)
target_compile_features(pomodoro_test PRIVATE cxx_std_17)
add_test(NAME pomodoro_test COMMAND $<TARGET_FILE:pomodoro_test>)

add_executable(themes_tracking_test
    themes_tracking_test.cpp
    ../main/stackchan/cards/themes.cpp
    ../main/stackchan/tracking/doa.cpp
    ../main/stackchan/tracking/face_pid.cpp
)
target_include_directories(themes_tracking_test PRIVATE ../main)
target_compile_features(themes_tracking_test PRIVATE cxx_std_17)
add_test(NAME themes_tracking_test COMMAND $<TARGET_FILE:themes_tracking_test>)

add_executable(frame_convert_test
    frame_convert_test.cpp
    ../main/stackchan/tracking/frame_convert.cpp
)
target_include_directories(frame_convert_test PRIVATE ../main)
target_compile_features(frame_convert_test PRIVATE cxx_std_17)
add_test(NAME frame_convert_test COMMAND $<TARGET_FILE:frame_convert_test>)


add_executable(led_mood_test led_mood_test.cpp ../main/stackchan/leds/led_mood.cpp)
target_include_directories(led_mood_test PRIVATE ../main)
target_compile_features(led_mood_test PRIVATE cxx_std_17)
add_test(NAME led_mood_test COMMAND $<TARGET_FILE:led_mood_test>)

add_executable(trace_test trace_test.cpp)
target_include_directories(trace_test PRIVATE ../main)
target_compile_features(trace_test PRIVATE cxx_std_17)
add_test(NAME trace_test COMMAND $<TARGET_FILE:trace_test>)

add_executable(audible_test audible_test.cpp)
target_include_directories(audible_test PRIVATE ../main)
target_compile_features(audible_test PRIVATE cxx_std_17)
add_test(NAME audible_test COMMAND $<TARGET_FILE:audible_test>)

add_executable(touch_gesture_test
    touch_gesture_test.cpp
    ../main/stackchan/touch/gesture_recognizer.cpp
)
target_include_directories(touch_gesture_test PRIVATE ../main)
target_compile_features(touch_gesture_test PRIVATE cxx_std_17)
add_test(NAME touch_gesture_test COMMAND $<TARGET_FILE:touch_gesture_test>)

add_executable(ambient_test
    ambient_test.cpp
    ../main/stackchan/sensors/ambient.cpp
)
target_include_directories(ambient_test PRIVATE ../main)
target_compile_features(ambient_test PRIVATE cxx_std_17)
add_test(NAME ambient_test COMMAND $<TARGET_FILE:ambient_test>)

add_executable(detection_filter_test detection_filter_test.cpp ../main/stackchan/tracking/detection_filter.cpp)
target_include_directories(detection_filter_test PRIVATE ../main)
target_compile_features(detection_filter_test PRIVATE cxx_std_17)
add_test(NAME detection_filter_test COMMAND $<TARGET_FILE:detection_filter_test>)

add_executable(glance_plan_test glance_plan_test.cpp)
target_include_directories(glance_plan_test PRIVATE ../main)
target_compile_features(glance_plan_test PRIVATE cxx_std_17)
add_test(NAME glance_plan_test COMMAND $<TARGET_FILE:glance_plan_test>)

add_executable(alarm_test alarm_test.cpp)
target_include_directories(alarm_test PRIVATE ../main)
target_compile_features(alarm_test PRIVATE cxx_std_17)
add_test(NAME alarm_test COMMAND $<TARGET_FILE:alarm_test>)

add_executable(idle_params_test idle_params_test.cpp)
target_include_directories(idle_params_test PRIVATE ../main)
target_compile_features(idle_params_test PRIVATE cxx_std_17)
add_test(NAME idle_params_test COMMAND $<TARGET_FILE:idle_params_test>)

add_executable(local_api_token_test local_api_token_test.cpp)
target_include_directories(local_api_token_test PRIVATE ../main)
target_compile_features(local_api_token_test PRIVATE cxx_std_17)
add_test(NAME local_api_token_test COMMAND $<TARGET_FILE:local_api_token_test>)

add_executable(json_escape_test json_escape_test.cpp)
target_include_directories(json_escape_test PRIVATE ../main)
target_compile_features(json_escape_test PRIVATE cxx_std_17)
add_test(NAME json_escape_test COMMAND $<TARGET_FILE:json_escape_test>)

add_executable(behaviour_codec_test behaviour_codec_test.cpp)
target_include_directories(behaviour_codec_test PRIVATE ../main)
target_compile_features(behaviour_codec_test PRIVATE cxx_std_17)
add_test(NAME behaviour_codec_test COMMAND $<TARGET_FILE:behaviour_codec_test>)

add_executable(sleep_memo_test sleep_memo_test.cpp)
target_include_directories(sleep_memo_test PRIVATE ../main)
target_compile_features(sleep_memo_test PRIVATE cxx_std_17)
add_test(NAME sleep_memo_test COMMAND $<TARGET_FILE:sleep_memo_test>)

add_executable(pairing_store_test pairing_store_test.cpp)
target_include_directories(pairing_store_test PRIVATE ../main)
target_compile_features(pairing_store_test PRIVATE cxx_std_17)
add_test(NAME pairing_store_test COMMAND $<TARGET_FILE:pairing_store_test>)

add_executable(pairing_client_test pairing_client_test.cpp)
target_include_directories(pairing_client_test PRIVATE ../main)
target_compile_features(pairing_client_test PRIVATE cxx_std_17)
add_test(NAME pairing_client_test COMMAND $<TARGET_FILE:pairing_client_test>)

add_executable(pairing_machine_test pairing_machine_test.cpp)
target_include_directories(pairing_machine_test PRIVATE ../main)
target_compile_features(pairing_machine_test PRIVATE cxx_std_17)
add_test(NAME pairing_machine_test COMMAND $<TARGET_FILE:pairing_machine_test>)

add_executable(static_ip_test static_ip_test.cpp)
target_include_directories(static_ip_test PRIVATE ../main)
target_compile_features(static_ip_test PRIVATE cxx_std_17)
add_test(NAME static_ip_test COMMAND $<TARGET_FILE:static_ip_test>)

add_executable(web_setup_core_test web_setup_core_test.cpp)
target_include_directories(web_setup_core_test PRIVATE ../main)
target_compile_features(web_setup_core_test PRIVATE cxx_std_17)
add_test(NAME web_setup_core_test COMMAND $<TARGET_FILE:web_setup_core_test>)

add_executable(look_at_me_test look_at_me_test.cpp)
target_include_directories(look_at_me_test PRIVATE ../main)
target_compile_features(look_at_me_test PRIVATE cxx_std_17)
add_test(NAME look_at_me_test COMMAND $<TARGET_FILE:look_at_me_test>)

add_executable(quiet_test quiet_test.cpp)
target_include_directories(quiet_test PRIVATE ../main)
target_compile_features(quiet_test PRIVATE cxx_std_17)
add_test(NAME quiet_test COMMAND $<TARGET_FILE:quiet_test>)

add_executable(double_talk_test double_talk_test.cpp)
target_include_directories(double_talk_test PRIVATE ../main)
target_compile_features(double_talk_test PRIVATE cxx_std_17)
add_test(NAME double_talk_test COMMAND $<TARGET_FILE:double_talk_test>)

add_executable(motion_limits_test motion_limits_test.cpp)
target_include_directories(motion_limits_test PRIVATE ../main)
target_compile_features(motion_limits_test PRIVATE cxx_std_17)
add_test(NAME motion_limits_test COMMAND $<TARGET_FILE:motion_limits_test>)

add_executable(modify_lock_test modify_lock_test.cpp)
target_include_directories(modify_lock_test PRIVATE ../main)
target_compile_features(modify_lock_test PRIVATE cxx_std_17)
add_test(NAME modify_lock_test COMMAND $<TARGET_FILE:modify_lock_test>)

add_executable(face_memory_test face_memory_test.cpp)
target_include_directories(face_memory_test PRIVATE ../main)
target_compile_features(face_memory_test PRIVATE cxx_std_17)
add_test(NAME face_memory_test COMMAND $<TARGET_FILE:face_memory_test>)

add_executable(face_lock_gesture_test face_lock_gesture_test.cpp)
target_include_directories(face_lock_gesture_test PRIVATE ../main)
target_compile_features(face_lock_gesture_test PRIVATE cxx_std_17)
add_test(NAME face_lock_gesture_test COMMAND $<TARGET_FILE:face_lock_gesture_test>)

add_executable(motion_grid_test motion_grid_test.cpp)
target_include_directories(motion_grid_test PRIVATE ../main)
target_compile_features(motion_grid_test PRIVATE cxx_std_17)
add_test(NAME motion_grid_test COMMAND $<TARGET_FILE:motion_grid_test>)

add_executable(organic_idle_test organic_idle_test.cpp)
target_include_directories(organic_idle_test PRIVATE ../main)
target_compile_features(organic_idle_test PRIVATE cxx_std_17)
add_test(NAME organic_idle_test COMMAND $<TARGET_FILE:organic_idle_test>)

add_executable(notify_queue_test notify_queue_test.cpp)
target_include_directories(notify_queue_test PRIVATE ../main)
target_compile_features(notify_queue_test PRIVATE cxx_std_17)
add_test(NAME notify_queue_test COMMAND $<TARGET_FILE:notify_queue_test>)

add_executable(color_follower_test color_follower_test.cpp)
target_include_directories(color_follower_test PRIVATE ../main)
target_compile_features(color_follower_test PRIVATE cxx_std_17)
add_test(NAME color_follower_test COMMAND $<TARGET_FILE:color_follower_test>)

add_executable(idle_snapshot_test idle_snapshot_test.cpp)
target_include_directories(idle_snapshot_test PRIVATE ../main)
target_compile_features(idle_snapshot_test PRIVATE cxx_std_17)
add_test(NAME idle_snapshot_test COMMAND $<TARGET_FILE:idle_snapshot_test>)

add_executable(velocity_track_test velocity_track_test.cpp)
target_include_directories(velocity_track_test PRIVATE ../main)
target_compile_features(velocity_track_test PRIVATE cxx_std_17)
add_test(NAME velocity_track_test COMMAND $<TARGET_FILE:velocity_track_test>)

add_executable(head_anchor_test head_anchor_test.cpp)
target_include_directories(head_anchor_test PRIVATE ../main)
target_compile_features(head_anchor_test PRIVATE cxx_std_17)
add_test(NAME head_anchor_test COMMAND $<TARGET_FILE:head_anchor_test>)
