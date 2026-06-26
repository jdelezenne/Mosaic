mosaic_register_external_library("qoi" "Quite OK Image Format")

include(FetchContent)
FetchContent_Declare(
	qoi
	GIT_REPOSITORY https://github.com/phoboslab/qoi.git
	GIT_TAG master
	GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(qoi)

add_library(
	qoi
	INTERFACE
)

target_include_directories(
	qoi
	INTERFACE
	${qoi_SOURCE_DIR}
)

set_target_properties(
	qoi
	PROPERTIES
		FOLDER "Externals/qoi"
)

