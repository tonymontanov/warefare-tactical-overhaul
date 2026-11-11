#!/usr/bin/perl
# W6: makes the background of the mission shop without the crew button painted on it.
#
#   perl tools/native/gen_shop_root.pl        (run from the repository root)
#
# The art of the game (textures\ui\pictures\GlobalShop\root.tga, 800x678, 32 bit, not compressed) has a
# disabled "crew" button painted at the place where the real button used to be. The mod moved that button
# and put "upgrade" next to it, so the painted one showed between them. The picture of the game is not
# changed: a copy with the button painted over goes to basis\textures\ui\pictures\wto\shop_root.tga,
# and basis\scripts\ui\GlobalShop.txt of the mod points to it.
use strict;
use warnings;

my $SRC = 'D:/Games/Warfare/_wto_vanilla/basis/textures/ui/pictures/GlobalShop/root.tga';
$SRC = 'D:/Games/Warfare/basis/textures/ui/pictures/GlobalShop/root.tga' unless -f $SRC;
my $DST = 'basis/textures/ui/pictures/wto/shop_root.tga';

# the painted button with a margin, and how far to the right the clean background is taken from
my ($X1, $Y1, $X2, $Y2, $SHIFT) = (348, 624, 455, 657, 108);

open(my $in, '<:raw', $SRC) or die "$SRC: $!\n";
my $d = do { local $/; <$in> };
close $in;
my ($idlen, undef, $type, undef, undef, undef, undef, undef, $w, $h, $bpp, $desc) = unpack('C C C v v C v v v v C C', $d);
die "unexpected format of $SRC\n" unless $type == 2 && $bpp == 32 && $w == 800 && $h == 678;
my $off = 18 + $idlen;
for my $y ($Y1 .. $Y2) {
    my $row = ($desc & 0x20) ? $y : $h - 1 - $y;
    my $n = $X2 - $X1 + 1;
    substr($d, $off + ($row * $w + $X1) * 4, $n * 4) = substr($d, $off + ($row * $w + $X1 + $SHIFT) * 4, $n * 4);
}
open(my $out, '>:raw', $DST) or die "$DST: $!\n";
print $out $d;
close $out;
print "$DST written\n";
