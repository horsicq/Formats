/* Copyright (c) 2017-2026 hors<horsicq@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#ifndef XELF_DEF_H
#define XELF_DEF_H

#include <QtGlobal>

#define S_ELF32_R_SYM(info) ((info) >> 8)
#define S_ELF32_R_TYPE(info) ((quint8)(info))
#define S_ELF32_R_INFO(sym, type) (((sym) << 8) + (quint8)(type))

#define S_ELF64_R_SYM(info) ((info) >> 32)
#define S_ELF64_R_TYPE(info) ((info) & 0xFFFFFFFFL)
#define S_ELF64_R_INFO(sym, type) (((sym) << 32) + ((type) & 0xFFFFFFFFL))

#define S_ELF32_ST_BIND(info) ((info) >> 4)
#define S_ELF32_ST_TYPE(info) ((info) & 0xF)
#define S_ELF32_ST_INFO(bind, type) (((bind) << 4) + ((type) & 0xF))

#define S_ELF64_ST_BIND(info) ((info) >> 4)
#define S_ELF64_ST_TYPE(info) ((info) & 0xF)
#define S_ELF64_ST_INFO(bind, type) (((bind) << 4) + ((type) & 0xF))

namespace XELF_DEF {
// typedef quint32        Elf32_Addr;
// typedef quint16        Elf32_Half;
// typedef quint32        Elf32_Off;
// typedef qint32         Elf32_Sword;
// typedef quint32        Elf32_Word;
// typedef quint32        Elf32_Size;

// typedef quint64        Elf64_Addr;
// typedef quint16        Elf64_Half;
// typedef quint64        Elf64_Off;
// typedef qint32         Elf64_Sword;
// typedef quint32        Elf64_Word;
// typedef quint64        Elf64_Size;
// typedef int64_t        Elf64_Sxword;
// typedef uint32_t       Elf64_Word;
// typedef uint64_t       Elf64_Lword;
// typedef uint64_t       Elf64_Xword;

const quint8 S_EI_NIDENT = 16;
const quint8 S_EI_MAG0 = 0;
const quint8 S_ELFMAG0 = 0x7F;
const quint8 S_EI_MAG1 = 1;
const quint8 S_ELFMAG1 = 'E';
const quint8 S_EI_MAG2 = 2;
const quint8 S_ELFMAG2 = 'L';
const quint8 S_EI_MAG3 = 3;
const quint8 S_ELFMAG3 = 'F';
// const quint8 ELFMAG          "\177ELF"
const quint32 S_ELFMAG = 0x464C457F;
const quint8 S_SELFMAG = 4;
const quint8 S_EI_CLASS = 4;      /* File class byte index */
const quint8 S_ELFCLASSNONE = 0;  /* Invalid class */
const quint8 S_ELFCLASS32 = 1;    /* 32-bit objects */
const quint8 S_ELFCLASS64 = 2;    /* 64-bit objects */
const quint8 S_EI_DATA = 5;       /* Data encodeing byte index */
const quint8 S_ELFDATANONE = 0;   /* Invalid data encoding */
const quint8 S_ELFDATA2LSB = 1;   /* 2's complement little endian */
const quint8 S_ELFDATA2MSB = 2;   /* 2's complement big endian */
const quint8 S_EI_VERSION = 6;    /* File version byte index */
const quint8 S_EV_NONE = 0;       /* Invalid ELF Version */
const quint8 S_EV_CURRENT = 1;    /* Current version */
const quint8 S_EI_OSABI = 7;      /* Operating system/ABI identification */
const quint8 S_EI_ABIVERSION = 8; /* ABI version */
const quint8 S_SHN_UNDEF = 0;
const quint16 S_SHN_ABS = 0xFFF1;
const quint16 S_SHN_COMMON = 0xFFF2;
const quint16 S_SHN_XINDEX = 0xFFFF;

const quint16 S_ET_NONE = 0;
const quint16 S_ET_REL = 1;
const quint16 S_ET_EXEC = 2;
const quint16 S_ET_DYN = 3;
const quint16 S_ET_CORE = 4;
const quint16 S_ET_NUM = 5;
const quint16 S_ET_LOPROC = 0xFF00;
const quint16 S_ET_HIPROC = 0xFFFF;

const quint32 S_DT_NULL = 0;      /* Marks end of dynamic section */
const quint32 S_DT_NEEDED = 1;    /* Name of needed library */
const quint32 S_DT_PLTRELSZ = 2;  /* Size in bytes of PLT relocs */
const quint32 S_DT_PLTGOT = 3;    /* Processor defined value */
const quint32 S_DT_HASH = 4;      /* Address of symbol hash table */
const quint32 S_DT_STRTAB = 5;    /* Address of string table */
const quint32 S_DT_SYMTAB = 6;    /* Address of symbol table */
const quint32 S_DT_RELA = 7;      /* Address of Rela relocs */
const quint32 S_DT_RELASZ = 8;    /* Total size of Rela relocs */
const quint32 S_DT_RELAENT = 9;   /* Size of one Rela reloc */
const quint32 S_DT_STRSZ = 10;    /* Size of string table */
const quint32 S_DT_RUNPATH = 29;  // Run path

const quint32 S_PT_LOAD = 1;
const quint32 S_PT_DYNAMIC = 2;
const quint32 S_PT_INTERP = 3;
const quint32 S_PT_NOTE = 4;

const quint32 S_SHT_NULL = 0;
const quint32 S_SHT_SYMTAB = 2;
const quint32 S_SHT_RELA = 4;
const quint32 S_SHT_DYNAMIC = 6;
const quint32 S_SHT_NOTE = 7;
const quint32 S_SHT_REL = 9;
const quint32 S_SHT_DYNSYM = 11;

const quint32 S_ELFOSABI_HPUX = 1;
const quint32 S_ELFOSABI_NETBSD = 2;
const quint32 S_ELFOSABI_LINUX = 3;
const quint32 S_ELFOSABI_HURD = 4;
const quint32 S_ELFOSABI_86OPEN = 5;
const quint32 S_ELFOSABI_SOLARIS = 6;
const quint32 S_ELFOSABI_AIX = 7;
const quint32 S_ELFOSABI_IRIX = 8;
const quint32 S_ELFOSABI_FREEBSD = 9;
const quint32 S_ELFOSABI_TRU64 = 10;
const quint32 S_ELFOSABI_MODESTO = 11;
const quint32 S_ELFOSABI_OPENBSD = 12;
const quint32 S_ELFOSABI_OPENVMS = 13;
const quint32 S_ELFOSABI_NSK = 14;
const quint32 S_ELFOSABI_AROS = 15;
const quint32 S_ELFOSABI_FENIXOS = 16;
const quint32 S_ELFOSABI_OPENVOS = 18;
const quint32 S_ELFOSABI_ARM_AEABI = 64;
const quint32 S_ELFOSABI_ARM = 97;

const quint32 S_ELF_NOTE_OS_LINUX = 0;
const quint32 S_ELF_NOTE_OS_GNU = 1;
const quint32 S_ELF_NOTE_OS_SOLARIS2 = 2;
const quint32 S_ELF_NOTE_OS_FREEBSD = 3;
const quint32 S_ELF_NOTE_OS_NETBSD = 4;
const quint32 S_ELF_NOTE_OS_SYLLABLE = 5;

// Additional constants (lane elf, additive)
const quint16 S_SHN_LORESERVE = 0xFF00;

const quint32 S_DT_SYMENT = 11;
const quint32 S_DT_SONAME = 14;
const quint32 S_DT_RPATH = 15;
const quint32 S_DT_REL = 17;
const quint32 S_DT_RELSZ = 18;
const quint32 S_DT_RELENT = 19;
const quint32 S_DT_PLTREL = 20;
const quint32 S_DT_JMPREL = 23;
const quint32 S_DT_RELRSZ = 35;
const quint32 S_DT_RELR = 36;
const quint32 S_DT_RELRENT = 37;
const quint32 S_DT_ANDROID_RELR = 0x6fffe000;
const quint32 S_DT_ANDROID_RELRSZ = 0x6fffe001;
const quint32 S_DT_GNU_HASH = 0x6ffffef5;
const quint32 S_DT_DEPAUDIT = 0x6ffffefb;
const quint32 S_DT_AUDIT = 0x6ffffefc;
const quint32 S_DT_VERSYM = 0x6ffffff0;
const quint32 S_DT_VERDEF = 0x6ffffffc;
const quint32 S_DT_VERDEFNUM = 0x6ffffffd;
const quint32 S_DT_VERNEED = 0x6ffffffe;
const quint32 S_DT_VERNEEDNUM = 0x6fffffff;
const quint32 S_DT_AUXILIARY = 0x7ffffffd;
const quint32 S_DT_FILTER = 0x7fffffff;

const quint32 S_PT_GNU_PROPERTY = 0x6474e553;

const quint32 S_SHT_STRTAB = 3;
const quint32 S_SHT_HASH = 5;
const quint32 S_SHT_NOBITS = 8;
const quint32 S_SHT_SYMTAB_SHNDX = 18;
const quint32 S_SHT_RELR = 19;
const quint32 S_SHT_ANDROID_RELR = 0x6fffff00;
const quint32 S_SHT_GNU_verdef = 0x6ffffffd;
const quint32 S_SHT_GNU_verneed = 0x6ffffffe;
const quint32 S_SHT_GNU_versym = 0x6fffffff;

const quint16 S_EM_SPARC = 2;
const quint16 S_EM_386 = 3;
const quint16 S_EM_MIPS = 8;
const quint16 S_EM_SPARC32PLUS = 18;
const quint16 S_EM_PPC = 20;
const quint16 S_EM_PPC64 = 21;
const quint16 S_EM_ARM = 40;
const quint16 S_EM_SPARCV9 = 43;
const quint16 S_EM_X86_64 = 62;
const quint16 S_EM_AARCH64 = 183;
const quint16 S_EM_RISCV = 243;

// Note types, owner "GNU"
const quint32 S_NT_GNU_ABI_TAG = 1;
const quint32 S_NT_GNU_HWCAP = 2;
const quint32 S_NT_GNU_BUILD_ID = 3;
const quint32 S_NT_GNU_GOLD_VERSION = 4;
const quint32 S_NT_GNU_PROPERTY_TYPE_0 = 5;
// Note types, owner "CORE" / "LINUX" (core files)
const quint32 S_NT_PRSTATUS = 1;
const quint32 S_NT_PRFPREG = 2;
const quint32 S_NT_PRPSINFO = 3;
const quint32 S_NT_TASKSTRUCT = 4;
const quint32 S_NT_AUXV = 6;
const quint32 S_NT_SIGINFO = 0x53494749;
const quint32 S_NT_FILE = 0x46494c45;

// GNU property types (NT_GNU_PROPERTY_TYPE_0)
const quint32 S_GNU_PROPERTY_STACK_SIZE = 1;
const quint32 S_GNU_PROPERTY_NO_COPY_ON_PROTECTED = 2;
const quint32 S_GNU_PROPERTY_AARCH64_FEATURE_1_AND = 0xc0000000;
const quint32 S_GNU_PROPERTY_X86_FEATURE_1_AND = 0xc0000002;
const quint32 S_GNU_PROPERTY_X86_ISA_1_NEEDED = 0xc0008002;

const quint16 S_VER_NDX_LOCAL = 0;
const quint16 S_VER_NDX_GLOBAL = 1;
const quint16 S_VERSYM_HIDDEN = 0x8000;
const quint16 S_VERSYM_VERSION = 0x7fff;
const quint16 S_VER_FLG_BASE = 0x1;
const quint16 S_VER_FLG_WEAK = 0x2;

struct Elf32_Ehdr {
    quint8 e_ident[S_EI_NIDENT]; /* ident bytes */
    quint16 e_type;              /* file type */
    quint16 e_machine;           /* target machine */
    quint32 e_version;           /* file version */
    quint32 e_entry;             /* start address */
    quint32 e_phoff;             /* phdr file offset */
    quint32 e_shoff;             /* shdr file offset */
    quint32 e_flags;             /* file flags */
    quint16 e_ehsize;            /* sizeof ehdr */
    quint16 e_phentsize;         /* sizeof phdr */
    quint16 e_phnum;             /* number phdrs */
    quint16 e_shentsize;         /* sizeof shdr */
    quint16 e_shnum;             /* number shdrs */
    quint16 e_shstrndx;          /* shdr string index */
};

struct Elf64_Ehdr {
    quint8 e_ident[S_EI_NIDENT]; /* ident bytes */
    quint16 e_type;              /* file type */
    quint16 e_machine;           /* target machine */
    quint32 e_version;           /* file version */
    quint64 e_entry;             /* start address */
    quint64 e_phoff;             /* phdr file offset */
    quint64 e_shoff;             /* shdr file offset */
    quint32 e_flags;             /* file flags */
    quint16 e_ehsize;            /* sizeof ehdr */
    quint16 e_phentsize;         /* sizeof phdr */
    quint16 e_phnum;             /* number phdrs */
    quint16 e_shentsize;         /* sizeof shdr */
    quint16 e_shnum;             /* number shdrs */
    quint16 e_shstrndx;          /* shdr string index */
};

struct Elf_Ehdr {
    quint8 e_ident[S_EI_NIDENT]; /* ident bytes */
    quint16 e_type;              /* file type */
    quint16 e_machine;           /* target machine */
    quint32 e_version;           /* file version */
    quint64 e_entry;             /* start address */
    quint64 e_phoff;             /* phdr file offset */
    quint64 e_shoff;             /* shdr file offset */
    quint32 e_flags;             /* file flags */
    quint16 e_ehsize;            /* sizeof ehdr */
    quint16 e_phentsize;         /* sizeof phdr */
    quint16 e_phnum;             /* number phdrs */
    quint16 e_shentsize;         /* sizeof shdr */
    quint16 e_shnum;             /* number shdrs */
    quint16 e_shstrndx;          /* shdr string index */
};

struct Elf32_Shdr {
    quint32 sh_name;      /* Section name (index into the section header string
                             table). */
    quint32 sh_type;      /* Section type. */
    quint32 sh_flags;     /* Section flags. */
    quint32 sh_addr;      /* Address in memory image. */
    quint32 sh_offset;    /* Offset in file. */
    quint32 sh_size;      /* Size in bytes. */
    quint32 sh_link;      /* Index of a related section. */
    quint32 sh_info;      /* Depends on section type. */
    quint32 sh_addralign; /* Alignment in bytes. */
    quint32 sh_entsize;   /* Size of each entry in section. */
};

struct Elf64_Shdr {
    quint32 sh_name;      /* Section name (index into the section header string
                             table). */
    quint32 sh_type;      /* Section type. */
    quint64 sh_flags;     /* Section flags. */
    quint64 sh_addr;      /* Address in memory image. */
    quint64 sh_offset;    /* Offset in file. */
    quint64 sh_size;      /* Size in bytes. */
    quint32 sh_link;      /* Index of a related section. */
    quint32 sh_info;      /* Depends on section type. */
    quint64 sh_addralign; /* Alignment in bytes. */
    quint64 sh_entsize;   /* Size of each entry in section. */
};

struct Elf_Shdr {
    quint32 sh_name;      /* Section name (index into the section header string
                             table). */
    quint32 sh_type;      /* Section type. */
    quint64 sh_flags;     /* Section flags. */
    quint64 sh_addr;      /* Address in memory image. */
    quint64 sh_offset;    /* Offset in file. */
    quint64 sh_size;      /* Size in bytes. */
    quint32 sh_link;      /* Index of a related section. */
    quint32 sh_info;      /* Depends on section type. */
    quint64 sh_addralign; /* Alignment in bytes. */
    quint64 sh_entsize;   /* Size of each entry in section. */
};

struct Elf32_Phdr {
    quint32 p_type;   /* entry type */
    quint32 p_offset; /* offset */
    quint32 p_vaddr;  /* virtual address */
    quint32 p_paddr;  /* physical address */
    quint32 p_filesz; /* file size */
    quint32 p_memsz;  /* memory size */
    quint32 p_flags;  /* flags */
    quint32 p_align;  /* memory & file alignment */
};

struct Elf64_Phdr {
    quint32 p_type;   /* entry type */
    quint32 p_flags;  /* flags */
    quint64 p_offset; /* offset */
    quint64 p_vaddr;  /* virtual address */
    quint64 p_paddr;  /* physical address */
    quint64 p_filesz; /* file size */
    quint64 p_memsz;  /* memory size */
    quint64 p_align;  /* memory & file alignment */
};

struct Elf_Phdr {
    quint32 p_type;   /* entry type */
    quint32 p_flags;  /* flags */
    quint64 p_offset; /* offset */
    quint64 p_vaddr;  /* virtual address */
    quint64 p_paddr;  /* physical address */
    quint64 p_filesz; /* file size */
    quint64 p_memsz;  /* memory size */
    quint64 p_align;  /* memory & file alignment */
};

struct Elf32_Dyn {
    qint32 d_tag;
    quint32 d_un;
};

struct Elf64_Dyn {
    qint64 d_tag;
    quint64 d_un;
};

struct Elf_Dyn {
    qint64 d_tag;
    quint64 d_un;
};

struct Elf32_Sym {
    quint32 st_name;  /* String table index of name. */
    quint32 st_value; /* Symbol value. */
    quint32 st_size;  /* Size of associated object. */
    quint8 st_info;   /* Type and binding information. */
    quint8 st_other;  /* Reserved (not used). */
    quint16 st_shndx; /* Section index of symbol. */
};

struct Elf64_Sym {
    quint32 st_name;
    quint8 st_info;
    quint8 st_other;
    quint16 st_shndx;
    quint64 st_value;
    quint64 st_size;
};

struct Elf_Sym {
    quint32 st_name;
    quint8 st_info;
    quint8 st_other;
    quint16 st_shndx;
    quint64 st_value;
    quint64 st_size;
};

struct Elf32_Rel {
    quint32 r_offset;
    quint32 r_info;
};

struct Elf32_Rela {
    quint32 r_offset;
    quint32 r_info;
    qint32 r_addend;
};

struct Elf64_Rel {
    quint64 r_offset;
    quint64 r_info;
};

struct Elf64_Rela {
    quint64 r_offset;
    quint64 r_info;
    qint64 r_addend;
};

// Symbol versioning (identical layout for ELFCLASS32 and ELFCLASS64)
struct Elf_Verdef {
    quint16 vd_version;
    quint16 vd_flags;
    quint16 vd_ndx;
    quint16 vd_cnt;
    quint32 vd_hash;
    quint32 vd_aux;
    quint32 vd_next;
};

struct Elf_Verdaux {
    quint32 vda_name;
    quint32 vda_next;
};

struct Elf_Verneed {
    quint16 vn_version;
    quint16 vn_cnt;
    quint32 vn_file;
    quint32 vn_aux;
    quint32 vn_next;
};

struct Elf_Vernaux {
    quint32 vna_hash;
    quint16 vna_flags;
    quint16 vna_other;
    quint32 vna_name;
    quint32 vna_next;
};

}  // namespace XELF_DEF
#endif  // XELF_DEF_H
