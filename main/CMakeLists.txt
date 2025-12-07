# 定义源文件变量：包含 app.cpp
set(SOURCES 
    "app.cpp" 
    "compoents/led/RGB.cpp"
    "compoents/audio/no_audio_codec.cpp"
    "compoents/storage/SD_card.cpp"
)

# 定义头文件目录变量：包含当前目录和 compoents/Inc
set(INCLUDE_DIRS 
    "." 
    "compoents/led"
    "compoents/audio"
    "compoents/storage"
)

# 注册组件时引用变量，SRCS是预定义参数，${变量名}用来指定变量
idf_component_register(
    SRCS ${SOURCES}
    INCLUDE_DIRS ${INCLUDE_DIRS}
)