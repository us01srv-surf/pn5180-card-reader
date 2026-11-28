idf_component_register(
    SRCS "src/cardreader.c"
         "src/cardreader_json.c"
    INCLUDE_DIRS "include"
    REQUIRES pn5180 emv
)
