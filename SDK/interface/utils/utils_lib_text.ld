        utils_text_start = .;
        *(.utils_text)

		. = ALIGN(4);
		vfs_ops_begin = .;
		KEEP(*(.vfs_operations))
		vfs_ops_end = .;

		. = ALIGN(4);
	    _resfile_ops_begin = .;
		PROVIDE(resfile_ops_begin = .);
	    KEEP(*(.resfile_ops))
	    _resfile_ops_end = .;
	    PROVIDE(resfile_ops_end = .);

		. = ALIGN(4);
		*(.utils_data_code)

        utils_text_end = .;
		. = ALIGN(4);
