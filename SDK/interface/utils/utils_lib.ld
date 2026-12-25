SECTIONS
{
    .data : ALIGN(4)
    {
#include "utils_lib_data.ld"
    } > ram0

    .bss (NOLOAD) :ALIGN(4)
    {
#include "utils_lib_bss.ld"
    } > ram0

    .text : ALIGN(4)
    {
#include "utils_lib_text.ld"
    } > code0

	.data_code ALIGN(4):
	{
#include "utils_lib_data_code.ld"
    } > ram0
}

