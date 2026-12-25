SECTIONS
{
    .data : ALIGN(4)
    {
#include "update_data.ld"
    } > ram0

    .bss (NOLOAD) :ALIGN(4)
    {
#include "update_bss.ld"
    } > ram0

    .text : ALIGN(4)
    {
#include "update_text.ld"
    } > code0


    UPDATE_CODE_TOTAL_SIZE = update_code_end - update_code_start;
}
