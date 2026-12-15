idf_component_register(SRCS         "main.cpp"
                                    "reassembly.cpp"
                                    "wifi.cpp"
                                    "faceIdentify.cpp"
                       INCLUDE_DIRS "."
                       EMBED_FILES  "andredepre.jpg"
                       REQUIRES     esp_wifi esp_event esp_netif nvs_flash esp_driver_gpio)
