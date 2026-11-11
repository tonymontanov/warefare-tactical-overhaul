#!/usr/bin/perl
# W6: разборщик PE32 для бинарников Warfare (только чтение).
#
#   perl pe_dump.pl <file> sections          - заголовок и секции
#   perl pe_dump.pl <file> exports           - таблица экспорта (ordinal, RVA, имя)
#   perl pe_dump.pl <file> imports [dll]     - таблица импорта (опционально только одна DLL)
#   perl pe_dump.pl <file> rtti              - классы MSVC RTTI: имя, VA таблицы виртуальных методов, число методов
#   perl pe_dump.pl <file> luareg <from> <to>- пары {имя, функция} (luaL_reg) в диапазоне файловых смещений (hex)
#   perl pe_dump.pl <file> hex <va> <len>    - дамп байтов по виртуальному адресу (hex)
#   perl pe_dump.pl <file> xref <va>         - где в файле встречается 4-байтовое значение <va>
#   perl pe_dump.pl <file> str <text>        - VA всех вхождений ASCII-строки
#
# Все адреса печатаются как VA (ImageBase + RVA), как их покажет дизассемблер.
use strict;
use warnings;

my ($file, $cmd, @args) = @ARGV;
die "usage: pe_dump.pl <file> <sections|exports|imports|rtti|luareg|hex|xref|str> [args]\n" unless $cmd;

open(my $fh, '<:raw', $file) or die "open $file: $!\n";
my $data = do { local $/; <$fh> };
close $fh;

sub u16 { unpack('v', substr($data, $_[0], 2)) }
sub u32 { unpack('V', substr($data, $_[0], 4)) }
sub cstr { my $o = shift; my $e = index($data, "\0", $o); substr($data, $o, $e - $o) }

die "not MZ\n" unless substr($data, 0, 2) eq 'MZ';
my $pe = u32(0x3C);
die "not PE\n" unless substr($data, $pe, 4) eq "PE\0\0";
my $machine = u16($pe + 4);
my $nsec    = u16($pe + 6);
my $tstamp  = u32($pe + 8);
my $optsz   = u16($pe + 20);
my $opt     = $pe + 24;
my $magic   = u16($opt);
die sprintf("not PE32 (magic %04X)\n", $magic) unless $magic == 0x10B;
my $entry = u32($opt + 16);
my $base  = u32($opt + 28);
my @dir   = map { [u32($opt + 96 + 8 * $_), u32($opt + 100 + 8 * $_)] } 0 .. 15;

my @sec;
for my $i (0 .. $nsec - 1) {
    my $o = $opt + $optsz + 40 * $i;
    my $name = substr($data, $o, 8); $name =~ s/\0+$//;
    push @sec, { name => $name, vsize => u32($o + 8), rva => u32($o + 12),
                 rsize => u32($o + 16), raw => u32($o + 20), flags => u32($o + 36) };
}

sub rva2off {
    my $rva = shift;
    for my $s (@sec) {
        return $rva - $s->{rva} + $s->{raw}
            if $rva >= $s->{rva} && $rva < $s->{rva} + $s->{rsize};
    }
    return undef;
}
sub off2rva {
    my $off = shift;
    for my $s (@sec) {
        return $off - $s->{raw} + $s->{rva}
            if $off >= $s->{raw} && $off < $s->{raw} + $s->{rsize};
    }
    return undef;
}
sub va2off { rva2off($_[0] - $base) }
sub off2va { my $r = off2rva($_[0]); defined $r ? $r + $base : undef }
sub sec_of_rva {
    my $rva = shift;
    for my $s (@sec) {
        my $sz = $s->{vsize} > $s->{rsize} ? $s->{vsize} : $s->{rsize};
        return $s if $rva >= $s->{rva} && $rva < $s->{rva} + $sz;
    }
    return undef;
}
sub is_code_va {
    my $s = sec_of_rva($_[0] - $base);
    return $s && ($s->{flags} & 0x20000000);
}

if ($cmd eq 'sections') {
    printf "machine %04X  sections %d  timestamp %s (%08X)\n", $machine, $nsec, scalar(gmtime($tstamp)), $tstamp;
    printf "ImageBase %08X  EntryPoint VA %08X\n", $base, $base + $entry;
    printf "%-8s %-10s %-10s %-10s %-10s %s\n", 'name', 'VA', 'vsize', 'raw', 'rsize', 'flags';
    for my $s (@sec) {
        my $f = join '', ($s->{flags} & 0x20000000 ? 'X' : '-'), ($s->{flags} & 0x40000000 ? 'R' : '-'),
                         ($s->{flags} & 0x80000000 ? 'W' : '-');
        printf "%-8s %08X   %08X   %08X   %08X   %s\n", $s->{name}, $base + $s->{rva}, $s->{vsize}, $s->{raw}, $s->{rsize}, $f;
    }
    my @dn = qw(export import resource exception security reloc debug arch globalptr tls loadcfg boundimp iat delayimp clr);
    for my $i (0 .. $#dn) {
        printf "dir %-9s RVA %08X size %08X\n", $dn[$i], @{ $dir[$i] } if $dir[$i][0];
    }
}
elsif ($cmd eq 'exports') {
    my ($rva, $size) = @{ $dir[0] };
    die "no export directory\n" unless $rva;
    my $o = rva2off($rva);
    my ($obase, $nfunc, $nname) = (u32($o + 16), u32($o + 20), u32($o + 24));
    my ($afunc, $aname, $aord) = map { rva2off(u32($o + $_)) } 28, 32, 36;
    printf "dll name: %s  functions %d  names %d  ordinal base %d\n", cstr(rva2off(u32($o + 12))), $nfunc, $nname, $obase;
    my %name;
    for my $i (0 .. $nname - 1) {
        $name{ u16($aord + 2 * $i) } = cstr(rva2off(u32($aname + 4 * $i)));
    }
    for my $i (0 .. $nfunc - 1) {
        my $f = u32($afunc + 4 * $i);
        next unless $f;
        my $fwd = ($f >= $rva && $f < $rva + $size) ? ' -> ' . cstr(rva2off($f)) : '';
        printf "%4d  %08X  %s%s\n", $obase + $i, $base + $f, $name{$i} // '(noname)', $fwd;
    }
}
elsif ($cmd eq 'imports') {
    my $only = $args[0] ? lc $args[0] : undef;
    my $o = rva2off($dir[1][0]) // die "no import directory\n";
    for (;; $o += 20) {
        my ($oft, $nrva, $ft) = (u32($o), u32($o + 12), u32($o + 16));
        last unless $nrva;
        my $dll = cstr(rva2off($nrva));
        next if $only && lc($dll) ne $only;
        print "$dll\n";
        my $t = rva2off($oft || $ft);
        for (my $i = 0;; $i++) {
            my $e = u32($t + 4 * $i);
            last unless $e;
            my $slot = $base + $ft + 4 * $i;
            if ($e & 0x80000000) { printf "  [%08X] ordinal %d\n", $slot, $e & 0xFFFF }
            else                 { printf "  [%08X] %s\n", $slot, cstr(rva2off($e) + 2) }
        }
    }
}
elsif ($cmd eq 'rtti') {
    # TypeDescriptor: [vtable type_info][0][".?AV..." | ".?AU..."]
    my %td;    # VA TypeDescriptor -> имя
    while ($data =~ /\.\?A[VU][^\0]{1,300}?@@\0/g) {
        my $o = $-[0] - 8;
        my $va = off2va($o) // next;
        my $n = substr($data, $-[0], $+[0] - $-[0] - 1);
        $td{$va} = $n;
    }
    # RTTICompleteObjectLocator: sig=0, offset, cdOffset, pTypeDescriptor, pClassHierarchy
    # vtable[-1] указывает на локатор.
    my %loc;   # VA локатора -> [имя, offset]
    for my $s (@sec) {
        next if $s->{flags} & 0x20000000;
        for (my $o = $s->{raw}; $o + 20 <= $s->{raw} + $s->{rsize}; $o += 4) {
            next unless u32($o) == 0;
            my $t = u32($o + 12);
            next unless exists $td{$t};
            $loc{ off2va($o) } = [$td{$t}, u32($o + 4)];
        }
    }
    my @out;
    for my $s (@sec) {
        next if $s->{flags} & 0x20000000;
        for (my $o = $s->{raw}; $o + 8 <= $s->{raw} + $s->{rsize}; $o += 4) {
            my $l = $loc{ u32($o) } or next;
            next unless is_code_va(u32($o + 4));
            my $n = 0;
            $n++ while $o + 4 + 4 * $n + 4 <= length($data) && is_code_va(u32($o + 4 + 4 * $n))
                       && !($n > 0 && exists $loc{ u32($o + 4 + 4 * $n - 4) } && 0);
            # остановиться, если следующая ячейка — локатор следующей таблицы
            my $k = 0;
            for ($k = 0; $k < $n; $k++) { last if $k > 0 && exists $loc{ u32($o + 4 + 4 * $k) } }
            push @out, [$l->[0], off2va($o + 4), $k, $l->[1]];
        }
    }
    printf "typedescriptors %d  vtables %d\n", scalar(keys %td), scalar(@out);
    for my $r (sort { $a->[0] cmp $b->[0] || $a->[3] <=> $b->[3] } @out) {
        printf "%08X  %3d  +%-3d %s\n", $r->[1], $r->[2], $r->[3], $r->[0];
    }
}
elsif ($cmd eq 'luareg') {
    my ($from, $to) = map { hex } @args;
    for (my $o = $from & ~3; $o < $to; $o += 4) {
        my ($pn, $pf) = (u32($o), u32($o + 4));
        my $no = va2off($pn) // next;
        next unless is_code_va($pf);
        my $n = cstr($no);
        next unless $n =~ /^[A-Za-z_][A-Za-z0-9_]{1,40}$/;
        printf "%08X  %-28s %08X\n", off2va($o), $n, $pf;
        $o += 4;
    }
}
elsif ($cmd eq 'luapush') {
    # Регистрация функций кодом: push имя; push L; call lua_pushstring; push N; push функция; push L; call lua_pushcclosure
    #   68 <имя> 5x FF Dx   6A <nup> 68 <функция> 5x FF (15 <iat> | Dx)
    for my $s (grep { $_->{flags} & 0x20000000 } @sec) {
        my $code = substr($data, $s->{raw}, $s->{rsize});
        while ($code =~ /\x68(.{4})[\x50-\x57]\xFF[\xD0-\xD7]\x6A(.)\x68(.{4})[\x50-\x57]\xFF/sg) {
            my ($pn, $nup, $pf) = (unpack('V', $1), ord $2, unpack('V', $3));
            my $no = va2off($pn) // next;
            next unless is_code_va($pf);
            printf "%08X  %-28s %08X  nup=%d\n", $base + $s->{rva} + $-[0], cstr($no), $pf, $nup;
        }
    }
}
elsif ($cmd eq 'hex') {
    my ($va, $len) = (hex $args[0], hex($args[1] // '40'));
    my $o = va2off($va) // die "VA not in file\n";
    for (my $i = 0; $i < $len; $i += 16) {
        my $chunk = substr($data, $o + $i, $len - $i < 16 ? $len - $i : 16);
        (my $asc = $chunk) =~ s/[^\x20-\x7E]/./g;
        printf "%08X  %-48s %s\n", $va + $i, join(' ', map { sprintf '%02X', ord } split //, $chunk), $asc;
    }
}
elsif ($cmd eq 'xref') {
    my $pat = pack('V', hex $args[0]);
    my $p = 0;
    while (($p = index($data, $pat, $p)) >= 0) {
        my $va = off2va($p);
        printf "file %08X  VA %s\n", $p, defined $va ? sprintf('%08X', $va) : '-';
        $p++;
    }
}
elsif ($cmd eq 'str') {
    my $p = 0;
    while (($p = index($data, $args[0], $p)) >= 0) {
        my $va = off2va($p);
        printf "file %08X  VA %s  %s\n", $p, defined $va ? sprintf('%08X', $va) : '-', cstr($p);
        $p++;
    }
}
else { die "unknown command $cmd\n" }
