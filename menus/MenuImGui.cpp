#include "imgui.h"
#include "imgui_impl_opengl2.h"

#include "BaseMenu.h"
#include "Utils.h"
#include "ItemsHolder.h"
#include "BaseWindow.h"
#include "PicButton.h"
#include "Action.h"
#include "CheckBox.h"
#include "Slider.h"
#include "SpinControl.h"
#include "Field.h"
#include "Table.h"
#include "Switch.h"
#include "Bitmap.h"
#include "BaseModel.h"
#include "keydefs.h"
#include "MenuImGui.h"

#include <strings.h>

static int g_ready = 0;
static int g_frame = 0;
static int g_mx = 0;
static int g_my = 0;
static int g_down = 0;
static int g_sent_down = 0;
static CMenuBaseItem *g_pending;
static int g_pending_key;
static int g_grab;
static int g_grab_slot;
static int g_grab_line;
static int g_grab_skip_mouse;
static int g_owns;
static int g_wheel;
static char g_grab_cmd[64];
static char g_grab_label[80];
static CMenuBaseModel *g_grab_model;

static void StripMenuColor( const char *in, char *out, int n )
{
	int o = 0;

	if( !out || n < 1 )
		return;
	if( !in )
	{
		out[0] = 0;
		return;
	}
	for( ; *in && o < n - 1; ++in )
	{
		if( *in == '^' && in[1] )
		{
			++in;
			continue;
		}
		out[o++] = *in;
	}
	out[o] = 0;
}

static const char *PrettyKey( const char *s )
{
	static const struct { const char *from; const char *to; } map[] = {
		{ "UPARROW", "Seta cima" },
		{ "DOWNARROW", "Seta baixo" },
		{ "LEFTARROW", "Seta esquerda" },
		{ "RIGHTARROW", "Seta direita" },
		{ "MWHEELUP", "Scroll cima" },
		{ "MWHEELDOWN", "Scroll baixo" },
		{ "MOUSE1", "Mouse 1" },
		{ "MOUSE2", "Mouse 2" },
		{ "MOUSE3", "Mouse 3" },
		{ "MOUSE4", "Mouse 4" },
		{ "MOUSE5", "Mouse 5" },
		{ "SPACE", "Espaco" },
		{ "CTRL", "Ctrl" },
		{ "SHIFT", "Shift" },
		{ "ALT", "Alt" },
		{ "ENTER", "Enter" },
		{ "ESCAPE", "Esc" },
		{ "TAB", "Tab" },
		{ "BACKSPACE", "Backspace" },
	};
	int i;

	if( !s || !s[0] )
		return "";
	for( i = 0; i < (int)( sizeof( map ) / sizeof( map[0] ) ); ++i )
	{
		if( !strcasecmp( s, map[i].from ) )
			return map[i].to;
	}
	return s;
}

bool MenuImGui_GrabKey( int key, int down )
{
	const char *kn;
	int old;

	if( !g_grab )
		return false;
	if( g_grab_skip_mouse && ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3 ) )
	{
		if( !down )
			g_grab_skip_mouse = 0;
		return true;
	}
	if( !down )
		return true;
	if( key == K_ESCAPE )
	{
		g_grab = 0;
		return true;
	}
	if( key == K_MWHEELUP )
		kn = "MWHEELUP";
	else if( key == K_MWHEELDOWN )
		kn = "MWHEELDOWN";
	else
		kn = EngFuncs::KeynumToString( key );
	if( kn && kn[0] && g_grab_cmd[0] )
	{
		if( g_grab_model )
			old = g_grab_model->BindKeyAt( g_grab_line, g_grab_slot );
		else
			old = -1;
		if( old >= 0 && old != key )
			EngFuncs::KEY_SetBinding( old, "" );
		EngFuncs::KEY_SetBinding( key, g_grab_cmd );
	}
	if( g_grab_model )
		g_grab_model->Update();
	g_grab = 0;
	return true;
}

bool MenuImGui_OwnsPointer( void )
{
	return g_owns != 0;
}

void MenuImGui_Wheel( int delta )
{
	g_wheel += delta;
}

static bool HasTable( CMenuItemsHolder *holder )
{
	for( int i = 0; i < holder->ItemCount(); ++i )
	{
		CMenuBaseItem *item = holder->GetItemByIndex( i );
		if( !item || !item->IsVisible() )
			continue;
		if( dynamic_cast<CMenuTable *>( item ) )
			return true;
		CMenuItemsHolder *child = dynamic_cast<CMenuItemsHolder *>( item );
		if( child && !child->IsWindow() && HasTable( child ) )
			return true;
	}
	return false;
}

static void DrawTable( CMenuTable *table )
{
	CMenuBaseModel *model = table->GetModel();
	int cols, rows, c, r;

	if( !model )
		return;

	cols = model->GetColumns();
	rows = model->GetRows();
	if( cols < 1 )
		return;
	if( cols > MAX_TABLE_COLUMNS )
		cols = MAX_TABLE_COLUMNS;

	if( rows <= 0 )
	{
		ImGui::TextUnformatted( "Lista vazia" );
		return;
	}

	float height = ImGui::GetContentRegionAvail().y - 36.0f;
	if( height < 180.0f )
		height = 180.0f;

	if( !ImGui::BeginTable( "##lista", cols,
		ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY |
		ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable | ImGuiTableFlags_SizingStretchProp,
		ImVec2( 0.0f, height ) ) )
		return;

	for( c = 0; c < cols; ++c )
		ImGui::TableSetupColumn( table->HeaderText( c ) );
	ImGui::TableHeadersRow();

	if( ImGuiTableSortSpecs *sort = ImGui::TableGetSortSpecs() )
	{
		if( sort->SpecsDirty && sort->SpecsCount > 0 )
		{
			bool ascend = sort->Specs[0].SortDirection != ImGuiSortDirection_Descending;
			table->SetSortingColumn( sort->Specs[0].ColumnIndex, ascend );
			table->_Event( QM_CHANGED );
			sort->SpecsDirty = false;
		}
	}

	for( r = 0; r < rows; ++r )
	{
		ImGui::TableNextRow();
		for( c = 0; c < cols; ++c )
		{
			const char *raw = model->GetCellText( r, c );
			char plain[96];
			const char *text;
			bool image = model->GetCellType( r, c ) != CELL_TEXT;

			StripMenuColor( raw, plain, sizeof( plain ) );
			text = ( c > 0 ) ? PrettyKey( plain ) : plain;
			ImGui::TableSetColumnIndex( c );
			if( image )
				text = ( raw && raw[0] ) ? "*" : "";
			if( !text )
				text = "";
			if( c == 0 )
			{
				char label[192];
				snprintf( label, sizeof( label ), "%s##row%d", text[0] ? text : " ", r );
				if( ImGui::Selectable( label, r == table->GetCurrentIndex(),
					ImGuiSelectableFlags_AllowDoubleClick ) )
				{
					table->SetCurrentIndex( r );
					table->_Event( QM_CHANGED );
					if( !model->IsBindRow( r ) && ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) )
						model->OnActivateEntry( r );
				}
			}
			else if( model->IsBindRow( r ) )
			{
				char id[96];
				const char *shown = text[0] ? text : "definir";
				const char *cmd = model->BindCommand( r );

				snprintf( id, sizeof( id ), "%s##k%d_%d", shown, c, r );
				if( ImGui::SmallButton( id ) && cmd && cmd[0] )
				{
					table->SetCurrentIndex( r );
					snprintf( g_grab_cmd, sizeof( g_grab_cmd ), "%s", cmd );
					snprintf( g_grab_label, sizeof( g_grab_label ), "%s", c == 1 ? "Tecla" : "Alternativa" );
					g_grab_model = model;
					g_grab_line = r;
					g_grab_slot = c - 1;
					g_grab_skip_mouse = 1;
					g_grab = 1;
				}
			}
			else
				ImGui::TextUnformatted( text );
		}
	}
	ImGui::EndTable();
}

static void Activate( CMenuBaseItem *item, int key )
{
	g_pending = item;
	g_pending_key = key;
}

static void DrawItem( CMenuBaseItem *item )
{
	if( !item || !item->IsVisible() )
		return;
	if( item->iFlags & ( QMF_HIDDENBYPARENT ) )
		return;

	CMenuItemsHolder *child = dynamic_cast<CMenuItemsHolder *>( item );
	if( child && !child->IsWindow() )
	{
		for( int i = 0; i < child->ItemCount(); ++i )
			DrawItem( child->GetItemByIndex( i ) );
		return;
	}
	if( dynamic_cast<CMenuBitmap *>( item ) )
		return;

	if( CMenuTable *table = dynamic_cast<CMenuTable *>( item ) )
	{
		ImGui::PushID( item );
		DrawTable( table );
		ImGui::PopID();
		return;
	}

	if( CMenuSwitch *sw = dynamic_cast<CMenuSwitch *>( item ) )
	{
		ImGui::PushID( item );
		for( int s = 0; s < sw->GetSwitchCount(); ++s )
		{
			if( s )
				ImGui::SameLine();
			if( ImGui::RadioButton( sw->GetSwitchName( s ), sw->GetState() == s ) )
				sw->SetState( s );
		}
		ImGui::PopID();
		return;
	}

	bool off = ( item->iFlags & ( QMF_GRAYED | QMF_INACTIVE ) ) != 0;
	const char *name = item->szName ? item->szName : "";

	ImGui::PushID( item );
	if( off )
		ImGui::BeginDisabled();

	if( CMenuCheckBox *box = dynamic_cast<CMenuCheckBox *>( item ) )
	{
		bool checked = box->bChecked;
		if( ImGui::Checkbox( name[0] ? name : "##box", &checked ) )
			Activate( box, K_ENTER );
	}
	else if( CMenuSlider *slider = dynamic_cast<CMenuSlider *>( item ) )
	{
		ImGui::Text( "%s  %.2f", name, slider->GetCurrentValue() );
		ImGui::SameLine();
		if( ImGui::SmallButton( "-" ) )
			Activate( slider, K_LEFTARROW );
		ImGui::SameLine();
		if( ImGui::SmallButton( "+" ) )
			Activate( slider, K_RIGHTARROW );
	}
	else if( CMenuSpinControl *spin = dynamic_cast<CMenuSpinControl *>( item ) )
	{
		ImGui::Text( "%s", name );
		ImGui::SameLine();
		if( ImGui::SmallButton( "<" ) )
			Activate( spin, K_LEFTARROW );
		ImGui::SameLine();
		if( ImGui::SmallButton( ">" ) )
			Activate( spin, K_RIGHTARROW );
	}
	else if( CMenuField *field = dynamic_cast<CMenuField *>( item ) )
	{
		static CMenuField *last = NULL;
		static char buf[UI_MAX_FIELD_LINE];
		if( last != field )
		{
			last = field;
			Q_strncpy( buf, field->GetBuffer() ? field->GetBuffer() : "", sizeof( buf ) );
		}
		ImGui::TextUnformatted( name );
		if( ImGui::InputText( "##field", buf, sizeof( buf ) ) )
		{
			field->SetBuffer( buf );
			field->WriteCvar();
		}
	}
	else if( name[0] && ( dynamic_cast<CMenuPicButton *>( item ) || dynamic_cast<CMenuAction *>( item ) ) )
	{
		if( ImGui::Selectable( name ) )
			Activate( item, K_ENTER );
		if( item->szStatusText && ImGui::IsItemHovered() )
			ImGui::SetTooltip( "%s", item->szStatusText );
	}

	if( off )
		ImGui::EndDisabled();
	ImGui::PopID();
}

static float MenuCvar( const char *name, float fallback )
{
	const char *s = EngFuncs::GetCvarString( name );

	if( !s || !s[0] )
		return fallback;
	return (float)atof( s );
}

static CMenuBaseItem *FindMenuItem( CMenuItemsHolder *holder, const char *want )
{
	int i;

	if( !holder || !want )
		return NULL;
	for( i = 0; i < holder->ItemCount(); ++i )
	{
		CMenuBaseItem *it = holder->GetItemByIndex( i );
		CMenuItemsHolder *child;

		if( !it || !it->IsVisible() )
			continue;
		child = dynamic_cast<CMenuItemsHolder *>( it );
		if( child && !child->IsWindow() )
		{
			CMenuBaseItem *found = FindMenuItem( child, want );
			if( found )
				return found;
			continue;
		}
		if( it->szName && !strcmp( it->szName, want ) )
			return it;
	}
	return NULL;
}

static float ItemSlider( CMenuItemsHolder *holder, const char *name, float fallback )
{
	CMenuSlider *s = dynamic_cast<CMenuSlider *>( FindMenuItem( holder, name ) );
	if( s )
		return s->GetCurrentValue();
	return MenuCvar( name, fallback );
}

static int ItemCheck( CMenuItemsHolder *holder, const char *name, const char *cvar )
{
	CMenuCheckBox *b = dynamic_cast<CMenuCheckBox *>( FindMenuItem( holder, name ) );
	if( b )
		return b->bChecked ? 1 : 0;
	return MenuCvar( cvar, 0.f ) > 0.5f;
}

static void PaintCrosshairPreview( CMenuItemsHolder *holder )
{
	int enhanced = ItemCheck( holder, "Enhanced crosshair", "xhair_enable" );
	int r = 50, g = 250, b = 50, a = 220;
	float len, gap, thick;
	ImVec2 p, br;
	ImDrawList *dl;
	float cx, cy;
	ImU32 col;
	static const int palette[5][3] = {
		{ 50, 250, 50 }, { 250, 50, 50 }, { 50, 50, 250 }, { 250, 250, 50 }, { 50, 250, 250 }
	};

	ImGui::Dummy( ImVec2( 280.f, 200.f ) );
	p = ImGui::GetItemRectMin();
	br = ImGui::GetItemRectMax();
	dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled( p, br, IM_COL32( 8, 10, 14, 255 ) );
	dl->AddRect( p, br, IM_COL32( 231, 176, 74, 255 ) );
	cx = ( p.x + br.x ) * 0.5f;
	cy = ( p.y + br.y ) * 0.5f;

	if( !enhanced )
	{
		CMenuSpinControl *color = dynamic_cast<CMenuSpinControl *>( FindMenuItem( holder, "Cor" ) );
		CMenuSpinControl *size = dynamic_cast<CMenuSpinControl *>( FindMenuItem( holder, "Tamanho" ) );
		int ic = color ? (int)color->GetCurrentValue() : 0;
		int isz = size ? (int)size->GetCurrentValue() : 0;
		if( ic >= 0 && ic < 5 )
		{
			r = palette[ic][0];
			g = palette[ic][1];
			b = palette[ic][2];
		}
		len = 16.f;
		if( isz == 1 ) len = 8.f;
		else if( isz == 2 ) len = 18.f;
		else if( isz == 3 ) len = 28.f;
		gap = 5.f;
		thick = 2.f;
	}
	else
	{
		r = (int)ItemSlider( holder, "Red", 0.f );
		g = (int)ItemSlider( holder, "Green", 255.f );
		b = (int)ItemSlider( holder, "Blue", 0.f );
		a = (int)ItemSlider( holder, "Alpha", 255.f );
		gap = 4.f + ItemSlider( holder, "Gap", 0.f );
		len = ItemSlider( holder, "Size", 8.f );
		thick = ItemSlider( holder, "Thickness", 2.f );
		if( len < 2.f ) len = 2.f;
		if( thick < 1.f ) thick = 1.f;
	}
	col = IM_COL32( r < 0 ? 0 : ( r > 255 ? 255 : r ), g < 0 ? 0 : ( g > 255 ? 255 : g ), b < 0 ? 0 : ( b > 255 ? 255 : b ), a < 0 ? 0 : ( a > 255 ? 255 : a ) );
	if( !enhanced || ItemCheck( holder, "Dot", "xhair_dot" ) )
		dl->AddRectFilled( ImVec2( cx - thick, cy - thick ), ImVec2( cx + thick, cy + thick ), col );
	if( enhanced && ItemCheck( holder, "T-Shape", "xhair_t" ) )
		;
	else
		dl->AddRectFilled( ImVec2( cx - thick * 0.5f, cy - gap - len ), ImVec2( cx + thick * 0.5f, cy - gap ), col );
	dl->AddRectFilled( ImVec2( cx - thick * 0.5f, cy + gap ), ImVec2( cx + thick * 0.5f, cy + gap + len ), col );
	dl->AddRectFilled( ImVec2( cx - gap - len, cy - thick * 0.5f ), ImVec2( cx - gap, cy + thick * 0.5f ), col );
	dl->AddRectFilled( ImVec2( cx + gap, cy - thick * 0.5f ), ImVec2( cx + gap + len, cy + thick * 0.5f ), col );
	dl->AddText( ImVec2( p.x + 8.f, p.y + 6.f ), IM_COL32( 231, 176, 74, 255 ), enhanced ? "Preview avancado" : "Preview classico" );
}

static const char *Title( CMenuItemsHolder *holder )
{
	const char *name = holder->szName ? holder->szName : "Menu";
	if( !strncmp( name, "CMenu", 5 ) )
		name += 5;
	if( !name[0] )
		return "Counter-Strike";
	return name;
}

bool MenuImGui_Draw( CMenuItemsHolder *holder )
{
	if( !holder || !holder->IsWindow() )
	{
		g_owns = 0;
		return false;
	}
	if( ScreenWidth < 64 || ScreenHeight < 64 )
	{
		g_owns = 0;
		return false;
	}

	bool wide = HasTable( holder ) || ( holder->szName && strstr( holder->szName, "Crosshair" ) );

	if( !g_ready )
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
		ImGui::GetIO().IniFilename = NULL;
		ImGui::StyleColorsDark();
		ImGui::GetStyle().WindowRounding = 0.0f;
		if( !ImGui_ImplOpenGL2_Init() )
		{
			ImGui::DestroyContext();
			g_owns = 0;
			return false;
		}
		g_ready = 1;
	}

	if( !g_frame )
	{
		ImGuiIO &io = ImGui::GetIO();
		io.DisplaySize = ImVec2( ScreenWidth, ScreenHeight );
		io.DeltaTime = 1.0f / 60.0f;
		io.MouseDrawCursor = false;
		io.AddMousePosEvent( (float)g_mx, (float)g_my );
		if( g_down != g_sent_down )
		{
			io.AddMouseButtonEvent( 0, g_down != 0 );
			g_sent_down = g_down;
		}
		if( g_wheel )
		{
			io.AddMouseWheelEvent( 0.0f, (float)g_wheel );
			g_wheel = 0;
		}
		ImGui_ImplOpenGL2_NewFrame();
		ImGui::NewFrame();
		g_frame = 1;
	}

	if( wide )
	{
		ImGui::SetNextWindowPos( ImVec2( 16.0f, 16.0f ), ImGuiCond_FirstUseEver );
		ImGui::SetNextWindowSize( ImVec2( ScreenWidth - 32.0f, ScreenHeight - 32.0f ), ImGuiCond_FirstUseEver );
	}
	else
	{
		ImGui::SetNextWindowPos( ImVec2( 72.0f, 150.0f ), ImGuiCond_FirstUseEver );
		ImGui::SetNextWindowSize( ImVec2( 420.0f, 0.0f ), ImGuiCond_Always );
	}
	ImGui::PushStyleColor( ImGuiCol_WindowBg, ImVec4( 0.0f, 0.0f, 0.0f, 0.62f ) );
	ImGui::PushStyleColor( ImGuiCol_Text, ImVec4( 1.0f, 1.0f, 1.0f, 1.0f ) );
	ImGui::PushStyleColor( ImGuiCol_Header, ImVec4( 1.0f, 0.69f, 0.0f, 0.35f ) );
	ImGui::PushStyleColor( ImGuiCol_HeaderHovered, ImVec4( 1.0f, 0.69f, 0.0f, 0.55f ) );
	ImGui::PushStyleColor( ImGuiCol_HeaderActive, ImVec4( 1.0f, 0.5f, 0.0f, 0.75f ) );
	char id[128];
	snprintf( id, sizeof( id ), "%s##win", Title( holder ) );
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse;
	if( !wide )
		flags |= ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize;
	bool open = ImGui::Begin( id, NULL, flags );
	if( open )
	{
		ImGui::TextColored( ImVec4( 1.0f, 0.69f, 0.0f, 1.0f ), "%s", Title( holder ) );
		if( holder->szName && strstr( holder->szName, "Crosshair" ) )
			PaintCrosshairPreview( holder );
		for( int i = 0; i < holder->ItemCount(); ++i )
			DrawItem( holder->GetItemByIndex( i ) );
		if( g_grab )
			ImGui::OpenPopup( "Selecione a tecla" );
		if( ImGui::BeginPopupModal( "Selecione a tecla", NULL, ImGuiWindowFlags_AlwaysAutoResize ) )
		{
			ImGui::TextUnformatted( "Selecione a tecla" );
			if( g_grab_label[0] )
				ImGui::TextDisabled( "%s", g_grab_label );
			ImGui::TextUnformatted( "Vale teclado, mouse e a rodinha." );
			ImGui::TextUnformatted( "Esc cancela" );
			if( !g_grab )
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
	}
	ImGui::End();
	ImGui::PopStyleColor( 5 );
	g_owns = 1;
	return true;
}

void MenuImGui_EndPass( void )
{
	CMenuBaseItem *item;
	int key;

	if( !g_frame )
		return;

	ImGui::Render();
	ImGui_ImplOpenGL2_RenderDrawData( ImGui::GetDrawData() );
	g_frame = 0;

	item = g_pending;
	key = g_pending_key;
	g_pending = NULL;
	if( !item )
		return;
	item->KeyDown( key );
	item->KeyUp( key );
}

void MenuImGui_Mouse( int x, int y )
{
	g_mx = x;
	g_my = y;
}

void MenuImGui_Button( int down )
{
	g_down = down ? 1 : 0;
}
