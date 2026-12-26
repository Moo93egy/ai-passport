idf_component_register(
    SRCS "main.c" "be_sim.c" "be_view.c" "be_ui.c" "be_art.c" "be_era.c" "be_rival.c" "be_age.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_timer nvs_flash
)
