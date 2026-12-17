set(GSM_FW_BIN "${CMAKE_CURRENT_LIST_DIR}/../firmware/gsm_valve.bin")

set(GSM_EMBED_FILES)
set(GSM_IMAGE_DEFINE)
if(EXISTS "${GSM_FW_BIN}")
    list(APPEND GSM_EMBED_FILES "../firmware/gsm_valve.bin")
    list(APPEND GSM_IMAGE_DEFINE "GSM_PROGRAMMER_HAS_IMAGE=1")
    message(STATUS "GSM programmer: embedding firmware/gsm_valve.bin")
else()
    message(WARNING "GSM programmer: firmware/gsm_valve.bin not present; upload will be disabled")
endif()

idf_component_register(
    SRCS
        "app_main.c"
        "programmer_oled.c"
        "gsm_ota_transport.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        esp_http_client
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        mbedtls
        app_update
        driver
        vfs
    EMBED_FILES
        ${GSM_EMBED_FILES}
)

if(GSM_IMAGE_DEFINE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ${GSM_IMAGE_DEFINE})
endif()
