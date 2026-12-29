META
{
  Parser = Menu;
  After = zUnionMenu.d;
  Namespace = zMimikkk;
};

// "Union & Plugins" > "Mimikkk plugins": the page that all plugins of Mimikkk share. Every one of them brings this same file along.
// A plugin only needs an item with a name like this one: MenuItem_Mimikkk_...

var int MimikkkPolish;    // set by the DLL

instance MenuItem_Union_Auto_Mimikkk(C_MENU_ITEM_UNION_DEF)
{
  text[0]          = "Mimikkk plugins";
  text[1]          = "Fast Save, Lockpick";
  onselaction[0]   = SEL_ACTION_STARTMENU;
  onselaction_s[0] = "zMimikkk:Menu_Mimikkk";
};

instance Menu_Mimikkk(C_MENU)
{
  C_MENU_DEF();
  backpic    = MENU_BACK_PIC;
  items[0]   = "";
  items[100] = "zMimikkk:MenuItem_MimikkkBack";
  flags      = flags | MENU_SHOW_INFO;
  Menu_SearchItems("*MENUITEM_MIMIKKK_*");
};

instance MenuItem_MimikkkBack(C_MENU_ITEM_DEF)
{
  backpic        = "";
  text[0]        = "Back";
  if (MimikkkPolish)
  {
    text[0]      = "Wstecz";
  };
  posx           = 0;
  posy           = 6500;
  dimx           = 8192;
  dimy           = 600;
  onselaction[0] = SEL_ACTION_BACK;
  flags          = flags | IT_TXT_CENTER;
};

instance MenuItem_Mimikkk_Title(C_MENU_ITEM)
{
  C_MENU_ITEM_DEF();
  text[0] = "MIMIKKK PLUGINS";
  type    = MENU_ITEM_TEXT;
  posx    = 0;
  posy    = 450;
  dimx    = 8100;
  flags   = flags & ~IT_SELECTABLE;
  flags   = flags | IT_TXT_CENTER;
};
