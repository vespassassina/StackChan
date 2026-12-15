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

add_executable(mic_bearing_test
    mic_bearing_test.cpp
    ../main/stackchan/tracking/mic_bearing.cpp
    ../main/stackchan/tracking/doa.cpp
)
target_include_directories(mic_bearing_test PRIVATE ../main)
target_compile_features(mic_bearing_test PRIVATE cxx_std_17)
add_test(NAME mic_bearing_test COMMAND $<TARGET_FILE:mic_bearing_test>)
