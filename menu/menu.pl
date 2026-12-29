# Makes the menu "Union & Plugins" > "Mimikkk plugins" > "Lockpick":  perl menu/menu.pl
# The texts are in code page 1250, like all Polish texts of the game. zLockpick.d and zMimikkk.d belong next to the DLL, in System\Autorun.
use strict; use warnings; use utf8;
# The names are only used here: Union takes a second function of the same name for a new version of the first one, also in another namespace
# key, English name, Polish name, English line, Polish line, choices
my @rows = (
  ['Mode', 'Way to pick a lock', 'Sposób otwierania', 'What you do with the pick. See below.', 'Co robisz wytrychem. Opisy są niżej.', 'Feel|Rings|Tumblers|Plates|Combination', 'Wyczucie|Pierścienie|Zapadki|Płytki|Kombinacja'],
  ['Level', 'Difficulty', 'Trudność', 'How hard locks are, and what a pick bears.', 'Jak trudny jest zamek i ile znosi wytrych.', 'Easy|Medium|Hard', 'Łatwa|Średnia|Trudna'],
  ['Mouse', 'Speed of the mouse', 'Szybkość myszy', 'How fast the mouse moves the pick.', 'Jak szybko mysz porusza wytrychem.', '50%|75%|100%|150%|200%', '50%|75%|100%|150%|200%'],
  ['Flat', 'Look of Feel', 'Wygląd Wyczucia', 'In depth, or the flat pictures of before.', 'Przestrzenny albo płaski, jak dawniej.', '3D|Flat', '3D|Płaski'],
);
my @about = (
  ['Feel: find the one right angle and turn the lock.', 'Wyczucie: znajdź jeden właściwy kąt i obróć zamek.'],
  ['Rings: set the rings in turn, from the outside in.', 'Pierścienie: ustaw je po kolei, od zewnątrz.'],
  ['Tumblers: kick one up and hold it at the top.', 'Zapadki: podbij każdą i zablokuj ją u góry.'],
  ['Plates: slide them until every pin stands up.', 'Płytki: przesuwaj je, aż wyskoczą wszystkie bolce.'],
  ['Combination: left and right, as in Gothic itself.', 'Kombinacja: lewo i prawo, jak w samym Gothicu.'],
  ['', ''],
  ['Easy: wide places, a pick bears more mistakes.', 'Łatwa: szerokie miejsca, wytrych znosi więcej.'],
  ['Medium: false clicks are quieter than the right one.', 'Średnia: fałszywe kliknięcia są cichsze.'],
  ['Hard: narrow places, more false clicks and links.', 'Trudna: ciasno, więcej fałszywych klików i powiązań.'],
);
sub both { my ($en, $pl) = @_; return qq{LockpickText("$en", "$pl")} }
my $out = <<'D';
META
{
  Parser = Menu;
  After = zUnionMenu.d;
  Namespace = zLockpick;
};

// Made by menu\menu.pl of zLockpick, so changes here get lost. https://github.com/Mimikkk/gothic-union-lockpick

const int LockpickRow_PY = 1250;
const int LockpickRow_DY = 420;
const int LockpickAbout_PY = 3200;
const int LockpickAbout_DY = 330;
var int LockpickPolish;    // set by the DLL

func string LockpickText(var string english, var string inPolish)
{
  if (LockpickPolish)
  {
    return inPolish;
  };
  return english;
};

instance MenuItem_LockpickBack(C_MENU_ITEM_DEF)
{
  backpic        = "";
  text[0]        = LockpickText("Back", "Wstecz");
  posx           = 0;
  posy           = 6500;
  dimx           = 8192;
  dimy           = 600;
  onselaction[0] = SEL_ACTION_BACK;
  flags          = flags | IT_TXT_CENTER;
};

prototype C_LOCKPICK_NAME(C_MENU_ITEM)
{
  C_MENU_ITEM_DEF();
  backpic        = "";
  fontname       = MENU_FONT_SMALL;
  posx           = 1000;
  dimx           = 6200;
  dimy           = 320;
  flags          = flags | IT_EFFECTS_NEXT;
  onselaction[0] = SEL_ACTION_UNDEF;
};

prototype C_LOCKPICK_VALUE(C_MENU_ITEM)
{
  C_MENU_ITEM_DEF();
  backpic  = MENU_CHOICE_BACK_PIC;
  type     = MENU_ITEM_CHOICEBOX;
  fontname = MENU_FONT_SMALL;
  posx     = 5000;
  dimx     = 2200;
  dimy     = 300;
  flags    = flags & ~IT_SELECTABLE;
  flags    = flags | IT_TXT_CENTER;
  onchgsetoptionsection = "LOCKPICK";
};

prototype C_LOCKPICK_ABOUT(C_MENU_ITEM)
{
  C_MENU_ITEM_DEF();
  backpic  = "";
  type     = MENU_ITEM_TEXT;
  fontname = MENU_FONT_SMALL;
  posx     = 1000;
  dimx     = 6800;
  dimy     = 320;
  flags    = flags & ~IT_SELECTABLE;
};

instance MenuItem_Mimikkk_Lockpick(C_MENU_ITEM)
{
  C_MENU_ITEM_DEF();
  backpic          = "";
  posx             = 0;
  posy             = 2300;
  dimx             = 8100;
  dimy             = 600;
  flags            = flags | IT_TXT_CENTER;
  text[0]          = "Lockpick";
  text[1]          = LockpickText("Picking locks: way, difficulty, look", "Otwieranie zamków: sposób, trudność, wygląd");
  onselaction[0]   = SEL_ACTION_STARTMENU;
  onselaction_s[0] = "zLockpick:Menu_Lockpick";
};

instance Menu_Lockpick(C_MENU)
{
  C_MENU_DEF();
  backpic    = MENU_BACK_PIC;
  items[0]   = "";
  items[100] = "zLockpick:MenuItem_LockpickBack";
  flags      = flags | MENU_SHOW_INFO;
  Menu_SearchItems("ZLOCKPICK:MENUITEM_LOCKPICK_*");
};

instance MenuItem_Lockpick_Title(C_MENU_ITEM)
{
  C_MENU_ITEM_DEF();
  text[0] = "LOCKPICK";
  type    = MENU_ITEM_TEXT;
  posx    = 0;
  posy    = 450;
  dimx    = 8100;
  flags   = flags & ~IT_SELECTABLE;
  flags   = flags | IT_TXT_CENTER;
};
D
my $n = 0;
for my $r (@rows) {
  my ($key, $nameEn, $namePl, $lineEn, $linePl, $en, $pl) = @$r;
  for ($lineEn, $linePl) { die "too long for the line at the bottom: $_\n" if length > 52 }
  $out .= "\ninstance MenuItem_Lockpick_$key(C_LOCKPICK_NAME)\n{\n  posy    = LockpickRow_PY + LockpickRow_DY * $n;\n  text[0] = " . both($nameEn, $namePl) . ";\n  text[1] = " . both($lineEn, $linePl) . ";\n};\n";
  $out .= "\ninstance MenuItem_Lockpick_${key}_Value(C_LOCKPICK_VALUE)\n{\n  posy           = LockpickRow_PY + LockpickRow_DY * $n;\n  onchgsetoption = \"$key\";\n  text[0]        = " . both($en, $pl) . ";\n};\n";
  $n++;
}
$n = 0;
for my $a (@about) {
  if ($a->[0]) { for (@$a) { die "too long: $_\n" if length > 52 } $out .= "\ninstance MenuItem_Lockpick_ZAbout$n(C_LOCKPICK_ABOUT)\n{\n  posy    = LockpickAbout_PY + LockpickAbout_DY * $n;\n  text[0] = " . both(@$a) . ";\n};\n" }
  $n++;
}
open my $f, '>:raw:encoding(cp1250)', 'menu/zLockpick.d' or die $!;
print $f $out;
close $f;
