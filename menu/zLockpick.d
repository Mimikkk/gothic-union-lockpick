META
{
  Parser = Menu;
  After = zUnionMenu.d;
  Namespace = zLockpick;
};

// Made by cargo xtask menu from menu\menu.toml, so changes here get lost. https://github.com/Mimikkk/gothic-union-lockpick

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
  text[1]          = LockpickText("Picking locks: way, difficulty, look", "Otwieranie zamków: sposób, trudnoœæ, wygl¹d");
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

instance MenuItem_Lockpick_Mode(C_LOCKPICK_NAME)
{
  posy    = LockpickRow_PY + LockpickRow_DY * 0;
  text[0] = LockpickText("Way to pick a lock", "Sposób otwierania");
  text[1] = LockpickText("What you do with the pick. See below.", "Co robisz wytrychem. Opisy s¹ ni¿ej.");
};

instance MenuItem_Lockpick_Mode_Value(C_LOCKPICK_VALUE)
{
  posy           = LockpickRow_PY + LockpickRow_DY * 0;
  onchgsetoption = "Mode";
  text[0]        = LockpickText("Feel|Rings|Tumblers|Plates|Combination", "Wyczucie|Pierœcienie|Zapadki|P³ytki|Kombinacja");
};

instance MenuItem_Lockpick_Level(C_LOCKPICK_NAME)
{
  posy    = LockpickRow_PY + LockpickRow_DY * 1;
  text[0] = LockpickText("Difficulty", "Trudnoœæ");
  text[1] = LockpickText("How hard locks are, and what a pick bears.", "Jak trudny jest zamek i ile znosi wytrych.");
};

instance MenuItem_Lockpick_Level_Value(C_LOCKPICK_VALUE)
{
  posy           = LockpickRow_PY + LockpickRow_DY * 1;
  onchgsetoption = "Level";
  text[0]        = LockpickText("Easy|Medium|Hard", "£atwa|Œrednia|Trudna");
};

instance MenuItem_Lockpick_Mouse(C_LOCKPICK_NAME)
{
  posy    = LockpickRow_PY + LockpickRow_DY * 2;
  text[0] = LockpickText("Speed of the mouse", "Szybkoœæ myszy");
  text[1] = LockpickText("How fast the mouse moves the pick.", "Jak szybko mysz porusza wytrychem.");
};

instance MenuItem_Lockpick_Mouse_Value(C_LOCKPICK_VALUE)
{
  posy           = LockpickRow_PY + LockpickRow_DY * 2;
  onchgsetoption = "Mouse";
  text[0]        = LockpickText("50%|75%|100%|150%|200%", "50%|75%|100%|150%|200%");
};

instance MenuItem_Lockpick_Flat(C_LOCKPICK_NAME)
{
  posy    = LockpickRow_PY + LockpickRow_DY * 3;
  text[0] = LockpickText("Look of Feel", "Wygl¹d Wyczucia");
  text[1] = LockpickText("In depth, or the flat pictures of before.", "Przestrzenny albo p³aski, jak dawniej.");
};

instance MenuItem_Lockpick_Flat_Value(C_LOCKPICK_VALUE)
{
  posy           = LockpickRow_PY + LockpickRow_DY * 3;
  onchgsetoption = "Flat";
  text[0]        = LockpickText("3D|Flat", "3D|P³aski");
};

instance MenuItem_Lockpick_ZAbout0(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 0;
  text[0] = LockpickText("Feel: find the one right angle and turn the lock.", "Wyczucie: znajdŸ jeden w³aœciwy k¹t i obróæ zamek.");
};

instance MenuItem_Lockpick_ZAbout1(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 1;
  text[0] = LockpickText("Rings: set the rings in turn, from the outside in.", "Pierœcienie: ustaw je po kolei, od zewn¹trz.");
};

instance MenuItem_Lockpick_ZAbout2(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 2;
  text[0] = LockpickText("Tumblers: kick one up and hold it at the top.", "Zapadki: podbij ka¿d¹ i zablokuj j¹ u góry.");
};

instance MenuItem_Lockpick_ZAbout3(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 3;
  text[0] = LockpickText("Plates: slide them until every pin stands up.", "P³ytki: przesuwaj je, a¿ wyskocz¹ wszystkie bolce.");
};

instance MenuItem_Lockpick_ZAbout4(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 4;
  text[0] = LockpickText("Combination: left and right, as in Gothic itself.", "Kombinacja: lewo i prawo, jak w samym Gothicu.");
};

instance MenuItem_Lockpick_ZAbout6(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 6;
  text[0] = LockpickText("Easy: wide places, a pick bears more mistakes.", "£atwa: szerokie miejsca, wytrych znosi wiêcej.");
};

instance MenuItem_Lockpick_ZAbout7(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 7;
  text[0] = LockpickText("Medium: false clicks are quieter than the right one.", "Œrednia: fa³szywe klikniêcia s¹ cichsze.");
};

instance MenuItem_Lockpick_ZAbout8(C_LOCKPICK_ABOUT)
{
  posy    = LockpickAbout_PY + LockpickAbout_DY * 8;
  text[0] = LockpickText("Hard: narrow places, more false clicks and links.", "Trudna: ciasno, wiêcej fa³szywych klików i powi¹zañ.");
};
