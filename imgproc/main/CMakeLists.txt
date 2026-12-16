idf_component_register(SRCS         "main.cpp"
                                    "reassembly.cpp"
                                    "wifi.cpp"
                                    "faceIdentify.cpp"
                                    "face_tracker.cpp"
                                    "web_stream.cpp"
                                    "frame_queue.cpp"
                       INCLUDE_DIRS "."
                       REQUIRES     esp_wifi esp_event esp_netif nvs_flash esp_driver_gpio esp_driver_ledc esp_http_server esp_timer)
