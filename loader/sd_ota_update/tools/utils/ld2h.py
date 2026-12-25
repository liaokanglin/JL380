#!/usr/bin/env python3.8
# -*- coding: utf-8 -*-

import sys
import re


if __name__ == "__main__":
    # 检查命令行参数数量
    if len(sys.argv) < 3:
        print("Usage: {} <input_file> <output_file>".format(sys.argv[0]))
        sys.exit(1)

    input_file = sys.argv[1]
    output_file = sys.argv[2]
    #  print(f"{input_file} --> {output_file}")

    # 正则表达式说明：
    # ^\s*                匹配行首的任意空白字符
    # (_[A-Z0-9_]+)       匹配以 '_' 开头，后续全部由大写字母、数字或下划线组成的宏名称
    # \s*=\s*ABSOLUTE\(   匹配等号两边的空白字符和字符串 "ABSOLUTE("
    # \s*(0x[0-9A-Fa-f]+)\s*   捕获十六进制数（如 0x8000000）
    # \);                匹配结束的字符串 ");"
    pattern = re.compile(r'^\s*(_[A-Z0-9_]+)\s*=\s*ABSOLUTE\(\s*(0x[0-9A-Fa-f]+)\s*\);')

    header_guard = "__MASKROM_STUBS_H__"

    # 打开输入文件和输出文件
    with open(input_file, 'r') as fin, open(output_file, 'w') as fout:
        fout.write("#ifndef  {}\n".format(header_guard))
        fout.write("#define  {}\n\n".format(header_guard))

        for line in fin:
            match = pattern.match(line)
            if match:
                macro_name = match.group(1)
                macro_value = match.group(2)
                # 写入转换后的 C 语言宏定义格式
                out_line = "#define    _{:<30} {}\n".format(macro_name, macro_value)
                #  print(out_line)
                fout.write(out_line)

        fout.write("\n#endif  /* {} */\n".format(header_guard))


