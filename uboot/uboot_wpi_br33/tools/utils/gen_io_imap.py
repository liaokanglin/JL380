import re
import sys
import os
import shutil
import filecmp
import difflib
import tempfile

HEADER_GUARD = "__CROSSBAR_DEF_H__"


def parse_struct_members(file_content,struct_name="JL_IMAP_TypeDef"):
    struct_pattern = re.compile(
        r"typedef\s+struct\s*\{(.*?)\}\s*" + re.escape(struct_name) + r"\s*;",
        re.S
    )
    match = struct_pattern.search(file_content)
    if not match:
        print(file_content)
        raise ValueError(f"未找到 {struct_name} 结构体")

    struct_body = match.group(1)

    member_pattern = re.compile(r"__RW\s+__u8\s+(\w+)\s*;")
    members = member_pattern.findall(struct_body)

    return [m for m in members if m != "XFI_TOTAL"]


def check_ports(file_content):
    ports = ['A','B','C','D','E','F','G','H','I']
    result = {}

    for p in ports:
        pattern = rf"#define\s+P{p}\d+_IN\s+\d+"
        result[p] = bool(re.search(pattern, file_content))

    # USB 特殊 IO
    result["USBDP"] = bool(re.search(r"#define\s+USBDP_IN\s+\d+", file_content))
    result["USBDM"] = bool(re.search(r"#define\s+USBDM_IN\s+\d+", file_content))

    return result


def generate_enum(members, struct_name="JL_IMAP"):
    lines = []
    if struct_name == "PMC_IMAP":
        lines.append("enum PMC_CROSSBAR_TABLE {")
    else:
        lines.append("enum PFI_TABLE {")
    for i, m in enumerate(members):
        comma = "," if i < len(members) - 1 else ""
        if struct_name == "PMC_IMAP":
            name = m.replace("PMC_FI_", "")
            lines.append(f"    PMC_PFI_{name} = ((u32)(&({struct_name}->{m}))),")
        else:
            name = m.replace("FI_", "")
            lines.append(f"    PFI_{name} = ((u32)(&({struct_name}->{m}))),")

    lines.append("};")
    return lines


def generate_port_macros(port_status,prefix="JL"):
    lines = []

    # A~I
    for p in ['A','B','C','D','E','F','G','H','I']:
        if not port_status[p]:
            lines.append(f"#define {prefix}_CROSSBAR_NO_P{p}   1")

    # USB
    if not port_status["USBDP"]:
        lines.append(f"#define {prefix}_CROSSBAR_NO_USBDP   1")

    if not port_status["USBDM"]:
        lines.append(f"#define {prefix}_CROSSBAR_NO_USBDM   1")

    return "\n".join(lines)


def wrap_header(enum_code, macros):
    extra = macros + "\n\n" if macros else ""

    return f"""#ifndef {HEADER_GUARD}
#define {HEADER_GUARD}


{extra}{enum_code}


#endif  /*{HEADER_GUARD}*/
"""


def find_all_io_imap(base_dir):
    targets = []
    for root, dirs, files in os.walk(base_dir):
        for name in files:
            if name.endswith("p33_io_imap.h"):
                continue
            if name.endswith("p11_io_imap.h"):
                continue
            if name.endswith("io_imap.h"):
                targets.append(os.path.join(root, name))
    return targets


def main(input_files, output_file):
    all_enum_code = []
    all_macros = []
    
    for file in input_files:
        print(f"处理: {file}")
        with open(file, "r", encoding="utf-8") as f:
            content = f.read()
            if file.endswith("pmc_io_imap.h"):
                members = parse_struct_members(content, "PMC_IMAP_TypeDef")
                port_status = check_ports(content)
                enum_code=[]
                #  enum_code.append('#include "power/pmc_hal.h"\n')
                e = generate_enum(members, "PMC_IMAP")
                enum_code.extend(e)
                macros = generate_port_macros(port_status, "PMC")
            else:
                members = parse_struct_members(content)
                port_status = check_ports(content)                
                enum_code = generate_enum(members)
                macros = generate_port_macros(port_status)
            all_enum_code.extend(enum_code)
            all_macros.append(macros)

    all_enum_code = "\n".join(all_enum_code)
    final_code = wrap_header(all_enum_code, "\n".join(all_macros))

    with open(output_file, "w", encoding="utf-8") as f:
        f.write(final_code)

    print(f"生成完成: {output_file}")


def find_io_imap(base_dir):
    """
    在 CPU 目录下查找 io_imap.h
    按优先级返回第一个存在的路径
    """
    candidates = [
        os.path.join(base_dir, "periph", "io_imap.h"),
        os.path.join(base_dir, "io_imap.h"),
        os.path.join(base_dir, "hal", "io_imap.h"),
    ]

    for path in candidates:
        if os.path.exists(path):
            return path

    return None

def generate_with_diff(io_imap_file, output_file):
    tmp_dir = "tmp"
    os.makedirs(tmp_dir, exist_ok=True)

    # 更安全的临时文件（避免并发冲突）
    fd, tmp_file = tempfile.mkstemp(prefix="gen_", suffix=".h", dir=tmp_dir)
    os.close(fd)

    try:
        # 1. 调用原 main，输出到 tmp
        main(io_imap_file, tmp_file)

        # 2. 如果目标文件不存在 → 直接生成
        if not os.path.exists(output_file):
            print(f"[INFO] 创建新文件: {output_file}")
            os.replace(tmp_file, output_file)
            return

        # 3. 内容比较
        if filecmp.cmp(tmp_file, output_file, shallow=False):
            print("[INFO] 内容无变化，跳过更新")
            os.remove(tmp_file)
            return

        # 4. 打印 diff
        print("[INFO] 检测到变更:")

        #  with open(output_file, 'r') as f_old, open(tmp_file, 'r') as f_new:
        #      diff = difflib.unified_diff(
        #          f_old.readlines(),
        #          f_new.readlines(),
        #          fromfile=output_file,
        #          tofile=tmp_file
        #      )
        #      for line in diff:
        #          print(line, end='')

        # 5. 原子替换
        os.replace(tmp_file, output_file)
        print(f"[INFO] 已更新 {output_file}")

    finally:
        if os.path.exists(tmp_file):
            os.remove(tmp_file)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("用法: python gen_enum.py <cpu_dir> <output.h>")
        sys.exit(1)

    cpu_dir = sys.argv[1]
    output_file = sys.argv[2]

    io_imap_file = find_all_io_imap(cpu_dir)

    if not io_imap_file:
        print(f"错误: 在 {cpu_dir} 下未找到 io_imap.h")
        sys.exit(1)

    generate_with_diff(io_imap_file, output_file)













