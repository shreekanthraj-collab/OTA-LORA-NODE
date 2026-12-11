set(GSM_FW_BIN "${CMAKE_CURRENT_LIST_DIR}/../firmware/gsm_valve.bin")

set(GSM_EMBED_FILES)
if(EXISTS "${GSM_FW_BIN}")
    list(APPEND GSM_EMBED_FILES "../firmware/gsm_valve.bin")
    message(STATUS "GSM programmer: embedding firmware/gsm_valve.bin")
else()
    message(WARNING "GSM programmer: firmware/gsm_valve.bin not present; build will contain no target image")
endif()

idf_component_register(
    SRCS
        "app_main.c"
        "gsm_ota_transport.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        esp_http_client
        mbedtls
        app_update
    EMBED_FILES
        ${GSM_EMBED_FILES}
)
