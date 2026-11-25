#!/usr/bin/perl
# W6: generates the widgets of the upgrade panel at the end of basis\scripts\ui\GlobalShop.txt (the shop
# before a mission) and basis\scripts\ui\ReinforcementShop.txt (the call of reinforcements in a battle).
#
#   perl tools/native/gen_panel.pl            (run from the repository root)
#
# Everything from the widget "wto_Back" to the end of a file is replaced (a file without it gets the widgets
# at the end), so the script can be run again after the layout below is changed. The button "wto_Upgrade"
# (next to "Manage") is not touched.
# The widgets are driven by basis\scripts\lua\wto.lua; WTO.ROWS there must equal $ROWS here.
# Design: docs\framework\design\upgrade_panel_spec.md, section 4.
#
# What the interface of the game can and cannot do (R6_engine_notes.md, 4.8):
#   - a caption of a text_button and a colour of a text are fixed in the layout, so a text that changes
#     colour is several text widgets on one place, one of them shown;
#   - widgets are drawn in the order of the file: the background first.
use strict;
use warnings;

my @FILES = ('basis/scripts/ui/GlobalShop.txt', 'basis/scripts/ui/ReinforcementShop.txt');
my $ROWS = 10;
my ($TITLE_LINES, $DESC_LINES) = (2, 17);       # WTO.TITLE_LINES, WTO.DESC_LINES in wto.lua
my $FONT = 'D:/Games/Warfare/basis/fonts/tahoma16b.fnt';   # the font of the panel texts

my ($GOLD, $WHITE, $GREEN, $RED, $GRAY) = ('0xffEAD68E', '0xffFFFFFF', '0xff7CCB5A', '0xffD9624F', '0xff808080');

my $B = chr(92); my $TAB = chr(9); my $CRLF = chr(13) . chr(10); my $T = $TAB x 5;

sub widget {
    my ($name, $type, $region, @props) = @_;
    join($TAB, $name, $type, ' ' . $region, '', '', '', '') . $CRLF
        . join('', map { $T . $_->[0] . $TAB . $_->[1] . $CRLF }
            (['tooltip_type', 'simple'], ['enabled', 'true'], ['scaled', 'false'], @props));
}
sub image  { my ($name, $region, $file) = @_; widget($name, 'widget', $region, ['image', $file]) }
sub text   { my ($name, $region, $color, $align, $single) = @_;
             widget($name, 'text', $region, ['align', $align], ['font', 'tahoma16b'], ($single ? ['single_line', 'true'] : ()), ['color', $color]) }
sub button { my ($name, $region, $key, $mode) = @_;
             widget($name, 'text_button', $region, ['align', 'hcenter|vcenter'],
                 ['image_normal', 'globalshop' . $B . 'tab_button_n.tga'], ['image_selected', 'globalshop' . $B . 'tab_button_o.tga'],
                 ['image_pressed', 'globalshop' . $B . 'tab_button_p.tga'], ['image_pressed_sel', 'globalshop' . $B . 'tab_button_p.tga'],
                 ['sound_selected', 'ui' . $B . 'over.wav'], ['sound_pressed', 'ui' . $B . 'click2.wav'], ['mode', $mode], ['text', $key],
                 ['font', 'tahoma16b'], ['color', $WHITE]) }

my $out = '';

# background: the dark green of the shop art under the unit lists (globalshop\root.tga, about #1F2620),
# as solid pictures of the mod: basis\textures\ui\pictures\wto\
$out .= image('wto_Back',  '17, 84, 789, 618', 'wto' . $B . 'panel_back.tga');
# the right part: a slightly lighter field for the description
$out .= image('wto_DescBack', '530, 148, 787, 524', 'wto' . $B . 'panel_field.tga');

# header line: title on the left, the total of the pending choice on the right (red: to pay, green: refund)
$out .= text('wto_Title',  '21, 88, 560, 106',  $GOLD,  'left|vcenter', 1);
$out .= text('wto_TotalR', '565, 88, 785, 106', $RED,   'right|vcenter', 1);
$out .= text('wto_TotalG', '565, 88, 785, 106', $GREEN, 'right|vcenter', 1);

# tabs and the two main buttons
# three tabs: the tab "modules" was dropped by the user (2026-11-11)
my @tabs = ('wto_tab_equipment', 'wto_tab_weapon', 'wto_tab_aux');
for my $k (1 .. 3) { my $x = 21 + ($k - 1) * 111; $out .= button("wto_Tab$k", "$x, 112, " . ($x + 101) . ", 141", $tabs[$k - 1], 'check') }
$out .= button('wto_Apply', '573, 112, 674, 141', 'wto_apply', 'normal');
$out .= button('wto_Close', '684, 112, 785, 141', 'wto_close', 'normal');

# the left part: rows. A row is either a group header or an option of the group.
for my $i (1 .. $ROWS) {
    my $y = 150 + ($i - 1) * 38; my $y2 = $y + 29;
    $out .= image("wto_Sel$i",  "19, " . ($y - 3) . ", 524, " . ($y2 + 3), 'globalshop' . $B . 'selection.tga');   # under the chosen option
    $out .= button("wto_Buy$i", "21, $y, 122, $y2", 'wto_buy', 'normal');
    $out .= text("wto_Hdr$i",   "21, $y, 520, $y2",  $GOLD,  'left|vcenter', 1);     # group header
    $out .= text("wto_Opt$i",   "132, $y, 400, $y2", $WHITE, 'left|vcenter', 1);     # option
    $out .= text("wto_OptG$i",  "132, $y, 400, $y2", $GRAY,  'left|vcenter', 1);     # option that cannot be chosen
    $out .= text("wto_Cost$i",  "404, $y, 520, $y2", $GOLD,  'right|vcenter', 1);    # neutral: chosen, free, note
    $out .= text("wto_CostR$i", "404, $y, 520, $y2", $RED,   'right|vcenter', 1);    # costs more than the current choice
    $out .= text("wto_CostG$i", "404, $y, 520, $y2", $GREEN, 'right|vcenter', 1);    # gives points back
}
# no scroll buttons: the rows are scrolled with the mouse wheel (wto.uiWheel, WTO.onWheel)

# the right part: description of the last option touched
# The text widget of the game does not wrap a long text, so the description is separate single lines;
# wto.lua splits the text by the widths of the font (basis\scripts\lua\wto_font.lua, written below).
for my $k (1 .. $TITLE_LINES) { my $y = 154 + ($k - 1) * 18; $out .= text("wto_DescTitle$k", "538, $y, 783, " . ($y + 18), $GOLD, 'left|vcenter', 1) }
for my $k (1 .. $DESC_LINES)  { my $y = 198 + ($k - 1) * 18; $out .= text("wto_Desc$k", "538, $y, 783, " . ($y + 18), $WHITE, 'left|vcenter', 1) }

# status line at the bottom
$out .= text('wto_Info', '21, 570, 785, 614', $WHITE, 'left|top', 0);

for my $file (@FILES) {
    open(my $in, '<:raw', $file) or die "$file: $!\n";
    my $text = do { local $/; <$in> };
    close $in;
    index($text, $CRLF . 'wto_Upgrade' . $TAB) >= 0 or die "button wto_Upgrade not found in $file\n";
    my $at = index($text, $CRLF . 'wto_Back' . $TAB);
    if ($at >= 0) { substr($text, $at + 2) = $out }
    else          { $text .= $CRLF if substr($text, -2) ne $CRLF; $text .= $out }
    open(my $o, '>:raw', $file) or die "$file: $!\n";
    print $o $text;
    close $o;
    my $n = () = $out =~ /^wto_/mg;
    print "$file: $n panel widgets written, $ROWS rows\n";
}

# widths of the characters of the font, for splitting the description into lines in wto.lua
open(my $fh, '<', $FONT) or die "$FONT: $!\n";
my %adv;
while (<$fh>) { $adv{$1} = $2 if /^char id=(\d+).*xadvance=(-?\d+)/ }
close $fh;
my @ids = grep { ($_ >= 32 && $_ < 127) || ($_ >= 0xA0 && $_ <= 0xBB) || ($_ >= 0x400 && $_ <= 0x45F) || ($_ >= 0x2010 && $_ <= 0x2030) || $_ == 0x2116 } sort { $a <=> $b } keys %adv;
my $lua = "-- Generated by tools\\native\\gen_panel.pl from basis\\fonts\\tahoma16b.fnt: width of a character by its code.\n"
        . "WTO.FONT_WIDTH = {\n";
my $line = '';
for my $id (@ids) { $line .= "[$id]=$adv{$id},"; if (length($line) > 100) { $lua .= "\t$line\n"; $line = '' } }
$lua .= "\t$line\n" if $line ne '';
$lua .= "}\n";
open(my $lo, '>:raw', 'basis/scripts/lua/wto_font.lua') or die "wto_font.lua: $!\n";
print $lo $lua;
close $lo;
print "wto_font.lua: " . scalar(@ids) . " characters\n";
