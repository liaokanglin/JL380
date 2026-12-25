SECTIONS
{
    .data ALIGN(32):SUBALIGN(4)
    {
#include "audio_cvp_lib_data.ld"
    } > ram0

    .bss (NOLOAD):SUBALIGN(4)
    {
#include "audio_cvp_lib_bss.ld"
    } > ram0

    .text ALIGN(32):SUBALIGN(4)
    {
#include "audio_cvp_lib_text.ld"
    } > code0

}
