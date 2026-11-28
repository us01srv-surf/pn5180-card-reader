idf_component_register(
    SRCS "src/network.c"
         "src/network_ap.c"
         "src/network_http.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_wifi esp_netif esp_event esp_http_server json settings storage readerdata download esp_timer
    EMBED_FILES "www/index.html"
)
