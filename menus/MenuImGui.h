#ifndef MENU_IMGUI_H
#define MENU_IMGUI_H

class CMenuItemsHolder;

void MenuImGui_Mouse( int x, int y );
void MenuImGui_Button( int down );
bool MenuImGui_Draw( CMenuItemsHolder *holder );
void MenuImGui_EndPass( void );
/* 1 = a tecla foi usada para gravar uma bind e o menu nao deve trata-la. */
bool MenuImGui_GrabKey( int key, int down );
bool MenuImGui_OwnsPointer( void );
void MenuImGui_Wheel( int delta );

#endif
