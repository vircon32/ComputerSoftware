// *****************************************************************************
    // include console logic headers
    #include "ConsoleLogic/V32Console.hpp"
    
    // include infrastructure headers
    #include "DesktopInfrastructure/Logger.hpp"
    
    // include emulator headers
    #include "GamepadsInput.hpp"
    #include "GUI.hpp"
    #include "Globals.hpp"
    
    // include C/C++ headers
    #include <stdexcept>        // [ C++ STL ] Exceptions
    #include <iostream>         // [ C++ STL ] I/O Streams
    #include <set>              // [ C++ STL ] Sets
    #include <climits>          // [ ANSI C ] Numeric limits
    
    // declare used namespaces
    using namespace std;
    using namespace V32;
// *****************************************************************************


// =============================================================================
//      DEFINITIONS FOR INPUT MAPPINGS
// =============================================================================


JoystickControl::JoystickControl()
{
    Type = JoystickControlTypes::None;
    ButtonIndex = -1;
    AxisIndex = -1;
    HatIndex = -1;
    AxisPositive = true;
    HatDirection = SDL_HAT_CENTERED;
}


// =============================================================================
//     OPERATION WITH GUIDS
// =============================================================================


bool operator==( const SDL_JoystickGUID& GUID1, const SDL_JoystickGUID& GUID2 )
{
    return !memcmp( &GUID1, &GUID2, sizeof(SDL_JoystickGUID) );
}

// -----------------------------------------------------------------------------

bool operator!=( const SDL_JoystickGUID& GUID1, const SDL_JoystickGUID& GUID2 )
{
    return memcmp( &GUID1, &GUID2, sizeof(SDL_JoystickGUID) );
}

// -----------------------------------------------------------------------------

bool operator<( const SDL_JoystickGUID& GUID1, const SDL_JoystickGUID& GUID2 )
{
    int Result = memcmp( &GUID1, &GUID2, sizeof(SDL_JoystickGUID) );
    return (Result < 0);
}

// -----------------------------------------------------------------------------

string GUIDToString( SDL_JoystickGUID GUID )
{
    char GUIDString[ 35 ];
    SDL_JoystickGetGUIDString( GUID, GUIDString, 34 );  
    return GUIDString;  
}

// -----------------------------------------------------------------------------

bool GUIDStringIsValid( const string& GUIDString )
{
    // length must be even and no greater than 32 characters
    if( GUIDString.size() > 32 ) return false;
    if( GUIDString.size() &  1 ) return false;
    
    // characters must be hexadecimal and lowercase
    for( char c: GUIDString )
    {
        if( isdigit( c ) ) continue;
        if( isupper( c ) ) return false;
        if( c < 'a' && c > 'f' ) return false;
    }
    
    return true;
}


// =============================================================================
//      GAMEPADS INPUT: INSTANCE HANDLING
// =============================================================================


GamepadsInput::GamepadsInput()
{
    SetDefaultProfiles();
    
    // command buttons are all initially unpressed
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
      CommandPressed[ Gamepad ] = false;
}

// -----------------------------------------------------------------------------

GamepadsInput::~GamepadsInput()
{
    // delete all joystick profiles
    for( auto Pair: JoystickProfiles )
      delete Pair.second;
    
    JoystickProfiles.clear();
}


// =============================================================================
//      GAMEPADS INPUT: HANDLING CONTROL PROFILES
// =============================================================================


void GamepadsInput::SetDefaultProfiles()
{
    // first delete any joystick profiles
    for( auto Pair: JoystickProfiles )
      delete Pair.second;
    
    JoystickProfiles.clear();
    
    // set the default keyboard profile
    KeyboardProfile.Left = SDLK_LEFT;
    KeyboardProfile.Right = SDLK_RIGHT;
    KeyboardProfile.Up = SDLK_UP;
    KeyboardProfile.Down = SDLK_DOWN;
    
    KeyboardProfile.ButtonA = SDLK_x;
    KeyboardProfile.ButtonB = SDLK_z;
    KeyboardProfile.ButtonX = SDLK_s;
    KeyboardProfile.ButtonY = SDLK_a;
    KeyboardProfile.ButtonL = SDLK_q;
    KeyboardProfile.ButtonR = SDLK_w;
    
    KeyboardProfile.ButtonStart = SDLK_RETURN;
    
    // by default Command button is not used
    KeyboardProfile.Command = -1;
}

// -----------------------------------------------------------------------------

void GamepadsInput::AddJoystickProfile( SDL_JoystickGUID NewJoystickGUID, JoystickMapping* NewJoystickProfile )
{
    JoystickProfiles[ NewJoystickGUID ] = NewJoystickProfile;
}

// -----------------------------------------------------------------------------

const map< SDL_JoystickGUID, JoystickMapping* >& GamepadsInput::ReadAllJoystickProfiles()
{
    return JoystickProfiles;
}

// -----------------------------------------------------------------------------

JoystickMapping* GamepadsInput::GetJoystickProfile( const string& ProfileName )
{
    for( auto Pair: JoystickProfiles )
      if( Pair.second->ProfileName == ProfileName )
        return Pair.second;
    
    return nullptr;
}

// -----------------------------------------------------------------------------

JoystickMapping* GamepadsInput::GetJoystickProfile( SDL_JoystickGUID GUID )
{
    auto Position = JoystickProfiles.find( GUID );
    
    if( Position == JoystickProfiles.end() )
      return nullptr;
    
    return Position->second;
}

// -----------------------------------------------------------------------------

KeyboardMapping& GamepadsInput::GetKeyboardProfile()
{
    return KeyboardProfile;
}


// =============================================================================
//      GAMEPADS INPUT: HANDLING DEVICES
// =============================================================================


void GamepadsInput::OpenAllJoysticks()
{
    // open all connected joysticks
    int NumberOfJoysticks = SDL_NumJoysticks();
    LOG( "Active joysticks: " + to_string( NumberOfJoysticks ) );
    
    for( int JoystickIndex = 0; JoystickIndex < NumberOfJoysticks; JoystickIndex++ )
    {
        SDL_Joystick* NewJoystick = SDL_JoystickOpen( JoystickIndex );
        
        if( NewJoystick )
        {
            SDL_JoystickGUID NewGUID = SDL_JoystickGetGUID( NewJoystick );
            Sint32 AddedInstanceID = SDL_JoystickInstanceID( NewJoystick );
            ConnectedJoysticks[ AddedInstanceID ] = NewGUID;
        }
    }
}

// -----------------------------------------------------------------------------

void GamepadsInput::CloseAllJoysticks()
{
    // close all connected joysticks
    for( auto Pair: ConnectedJoysticks )
    {
        SDL_Joystick* ClosedJoystick = SDL_JoystickFromInstanceID( Pair.first );
        SDL_JoystickClose( ClosedJoystick );
    }
}

// -----------------------------------------------------------------------------

// this will assign all input devices to Vircon32 gamepads from scratch,
// with no regard for preserving their previous states; this needs to
// be done at emulator startup or when input configuration is changed
// (loading new settings or changing gamepads from emulator menus)
void GamepadsInput::AssignAllInputDevices()
{
    set< SDL_JoystickID > MappedInstanceIDs;
    bool IsKeyboardUsed = false;
    
    // update mappings for gamepads
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        DeviceInfo* GamepadDevice = &MappedGamepads[ Gamepad ];
        
        // preemptively disconnect the gamepad
        Console.SetGamepadConnection( Gamepad, false );
        
        // process non-joystick devices
        if( GamepadDevice->Type == DeviceTypes::NoDevice )
          continue;
        
        if( GamepadDevice->Type == DeviceTypes::Keyboard )
        {
            // allow only for 1 gamepad to use the keyboard
            if( IsKeyboardUsed )
              GamepadDevice->Type = DeviceTypes::NoDevice;
              
            else
            {
                IsKeyboardUsed = true;
                Console.SetGamepadConnection( Gamepad, true );
            }
            
            continue;
        }
        
        // preemptively set an unused instance ID in case errors happen
        GamepadDevice->InstanceID = -1;
        
        // test every connected joystick
        for( auto Pair = ConnectedJoysticks.begin(); Pair != ConnectedJoysticks.end(); Pair++ )
        {
            SDL_JoystickID JoystickInstanceID = Pair->first;
            SDL_JoystickGUID JoystickGUID = Pair->second;
            
            if( GamepadDevice->GUID != JoystickGUID )
              continue;
            
            // for multiple identical joysticks, make sure
            // we are only using 1 for each separate gamepad
            if( MappedInstanceIDs.find( JoystickInstanceID ) == MappedInstanceIDs.end() )
            {
                MappedInstanceIDs.insert( JoystickInstanceID );
                GamepadDevice->InstanceID = JoystickInstanceID;
                Console.SetGamepadConnection( Gamepad, true );
                break;
            }
        }
    }
}

// -----------------------------------------------------------------------------

// Unlike AssignInputDevices, this only changes gamepads that are waiting for
// their joystick. All others keep their state, so that (dis)connecting a
// joystick in the middle of a game does not affect the rest of players
void GamepadsInput::AssignFreeJoysticks()
{
    // find which joysticks are already in use
    set< SDL_JoystickID > MappedInstanceIDs;
    
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
      if( MappedGamepads[ Gamepad ].Type == DeviceTypes::Joystick )
        MappedInstanceIDs.insert( MappedGamepads[ Gamepad ].InstanceID );
    
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        DeviceInfo* GamepadDevice = &MappedGamepads[ Gamepad ];
        
        if( GamepadDevice->Type != DeviceTypes::Joystick || GamepadDevice->InstanceID != -1 )
          continue;
        
        for( auto Pair: ConnectedJoysticks )
        {
            // avoid processing joysticks that were already assigned
            if( GamepadDevice->GUID != Pair.second || MappedInstanceIDs.count( Pair.first ) )
              continue;
            
            // assign only one joystick to this gamepad
            MappedInstanceIDs.insert( Pair.first );
            GamepadDevice->InstanceID = Pair.first;
            Console.SetGamepadConnection( Gamepad, true );
            break;
        }
    }
}


// =============================================================================
//      GAMEPADS INPUT: PROCESSING INPUT EVENTS
// =============================================================================


void GamepadsInput::ProcessEvent( SDL_Event Event )
{
    switch( Event.type )
    {
        case SDL_JOYDEVICEADDED:
            ProcessJoystickAdded( Event );
            break;
        case SDL_JOYDEVICEREMOVED:
            ProcessJoystickRemoved( Event );
            break;
        case SDL_JOYAXISMOTION:
            ProcessJoystickAxisMotion( Event );
            break;
        case SDL_JOYHATMOTION:
            ProcessJoystickHatMotion( Event );
            break;
        case SDL_JOYBUTTONDOWN:
            ProcessJoystickButtonDown( Event );
            break;
        case SDL_JOYBUTTONUP:
            ProcessJoystickButtonUp( Event );
            break;
        case SDL_KEYDOWN:
            ProcessKeyDown( Event );
            break;
        case SDL_KEYUP:
            ProcessKeyUp( Event );
            break;
    }
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessJoystickAdded( SDL_Event Event )
{
    // access the joystick
    SDL_Joystick* NewJoystick = SDL_JoystickOpen( Event.jdevice.which );
    
    if( NewJoystick )
    {
        // find out joystick instance ID and GUID
        SDL_JoystickGUID NewGUID = SDL_JoystickGetGUID( NewJoystick );
        Sint32 AddedInstanceID = SDL_JoystickInstanceID( NewJoystick );
        
        // update the list of connected joysticks
        ConnectedJoysticks[ AddedInstanceID ] = NewGUID;
    }
    
    // use it for a gamepad that was waiting for it
    AssignFreeJoysticks();
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessJoystickRemoved( SDL_Event Event )
{
    // find out joystick instance ID and GUID
    Sint32 RemovedInstanceID = Event.jdevice.which;
    SDL_Joystick* OldJoystick = SDL_JoystickFromInstanceID( RemovedInstanceID );
    
    // update the list of connected joysticks
    ConnectedJoysticks.erase( RemovedInstanceID );
    SDL_JoystickClose( OldJoystick );
    
    // disconnect only the gamepad that was using it
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        DeviceInfo* GamepadDevice = &MappedGamepads[ Gamepad ];
        
        if( GamepadDevice->Type != DeviceTypes::Joystick || GamepadDevice->InstanceID != RemovedInstanceID )
          continue;
        
        GamepadDevice->InstanceID = -1;
        Console.SetGamepadConnection( Gamepad, false );
    }
    
    // another identical joystick may be able to replace it
    AssignFreeJoysticks();
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessJoystickAxisMotion( SDL_Event Event )
{
    Uint8 AxisIndex = Event.jaxis.axis;
    Sint16 AxisPosition = Event.jaxis.value;
    Sint32 InstanceID = Event.jaxis.which;
    SDL_Joystick* Joystick = SDL_JoystickFromInstanceID( InstanceID );
    SDL_JoystickGUID GUID = SDL_JoystickGetGUID( Joystick );
    
    // we need to process both directions in this axis
    // at the same time, because they are correlated.
    // But be careful because it could happen that not
    // both directions have been mapped
    
    // joystick could be analog, so allow for
    // a dead zone in the center of +/- 50%
    bool PositivePressed = (AxisPosition > +16000);
    bool NegativePressed = (AxisPosition < -16000);
    
    // check all gamepads
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        // non-connected gamepads are ignored
        if( !Console.HasGamepad( Gamepad ) )
          continue;
        
        // check if mapped device is a joystick
        if( MappedGamepads[ Gamepad ].Type != DeviceTypes::Joystick )
          continue;
          
        // check if mapped device is this specific joystick
        if( MappedGamepads[ Gamepad ].InstanceID != InstanceID
        ||  MappedGamepads[ Gamepad ].GUID != GUID )
          continue;
        
        // obtain the applicable joystick profile
        auto Position = JoystickProfiles.find( GUID );
        
        if( Position == JoystickProfiles.end() )
          continue;
        
        JoystickMapping* JoystickProfile = Position->second;
        
        // if the command button is mapped to an axis
        // check it before any regular controls
        if( JoystickProfile->Command.IsAxis() )
          if( AxisIndex == JoystickProfile->Command.AxisIndex )
            CommandPressed[ Gamepad ] = JoystickProfile->Command.AxisPositive? PositivePressed : NegativePressed;
        
        // check the mapped axes for directions
        if( JoystickProfile->Left.IsAxis() )
          if( AxisIndex == JoystickProfile->Left.AxisIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Left, JoystickProfile->Left.AxisPositive? PositivePressed : NegativePressed );
        
        if( JoystickProfile->Right.IsAxis() )
          if( AxisIndex == JoystickProfile->Right.AxisIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Right, JoystickProfile->Right.AxisPositive? PositivePressed : NegativePressed );
        
        if( JoystickProfile->Up.IsAxis() )
          if( AxisIndex == JoystickProfile->Up.AxisIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Up, JoystickProfile->Up.AxisPositive? PositivePressed : NegativePressed );
        
        if( JoystickProfile->Down.IsAxis() )
          if( AxisIndex == JoystickProfile->Down.AxisIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Down, JoystickProfile->Down.AxisPositive? PositivePressed : NegativePressed );
        
        // when command is pressed, check only for button combinations
        // (regular button presses are ignored until command is released)
        if( CommandPressed[ Gamepad ] )
        {
            // hold Command + press X = Reset
            if( JoystickProfile->ButtonX.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonX.AxisIndex )
              {
                  bool IsPressed = JoystickProfile->ButtonX.AxisPositive? PositivePressed : NegativePressed;
                  
                  if( IsPressed )
                    Console.Reset();
              }
            
            // hold Command + press L = Save state
            if( JoystickProfile->ButtonL.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonL.AxisIndex )
              {
                  bool IsPressed = JoystickProfile->ButtonL.AxisPositive? PositivePressed : NegativePressed;
                  
                  if( IsPressed )
                  {
                      GUI_SaveState();
                      CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
                  }
              }
            
            // hold Command + press R = Load state
            if( JoystickProfile->ButtonR.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonR.AxisIndex )
              {
                  bool IsPressed = JoystickProfile->ButtonR.AxisPositive? PositivePressed : NegativePressed;
                  
                  if( IsPressed && CommandPressed[ Gamepad ] )
                  {
                      GUI_LoadState();
                      CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
                  }
              }
            
            // hold Command + press Start = Quit emulator
            if( JoystickProfile->ButtonStart.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonStart.AxisIndex )
              {
                  bool IsPressed = JoystickProfile->ButtonStart.AxisPositive? PositivePressed : NegativePressed;
                  
                  if( IsPressed )
                    GlobalLoopActive = false;
              }
        }
        
        // only when command is not pressed check the mapped axes for buttons
        else
        {
            if( JoystickProfile->ButtonA.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonA.AxisIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonA, JoystickProfile->ButtonA.AxisPositive? PositivePressed : NegativePressed );
            
            if( JoystickProfile->ButtonB.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonB.AxisIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonB, JoystickProfile->ButtonB.AxisPositive? PositivePressed : NegativePressed );
            
            if( JoystickProfile->ButtonY.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonY.AxisIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonY, JoystickProfile->ButtonY.AxisPositive? PositivePressed : NegativePressed );
            
            if( JoystickProfile->ButtonX.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonX.AxisIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonX, JoystickProfile->ButtonX.AxisPositive? PositivePressed : NegativePressed );
            
            if( JoystickProfile->ButtonL.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonL.AxisIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonL, JoystickProfile->ButtonL.AxisPositive? PositivePressed : NegativePressed );
            
            if( JoystickProfile->ButtonR.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonR.AxisIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonR, JoystickProfile->ButtonR.AxisPositive? PositivePressed : NegativePressed );
            
            if( JoystickProfile->ButtonStart.IsAxis() )
              if( AxisIndex == JoystickProfile->ButtonStart.AxisIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonStart, JoystickProfile->ButtonStart.AxisPositive? PositivePressed : NegativePressed );
        }
    }
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessJoystickHatMotion( SDL_Event Event )
{
    Uint8 HatIndex = Event.jhat.hat;
    Uint8 HatDirection = Event.jhat.value;
    Sint32 InstanceID = Event.jhat.which;
    SDL_Joystick* Joystick = SDL_JoystickFromInstanceID( InstanceID );
    SDL_JoystickGUID GUID = SDL_JoystickGetGUID( Joystick );
    
    // SDL treats hat directions similar to a d-pad: we are
    // given its current direction with combinable flags
    
    // check all gamepads
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        // non-connected gamepads are ignored
        if( !Console.HasGamepad( Gamepad ) )
          continue;
        
        // check if mapped device is a joystick
        if( MappedGamepads[ Gamepad ].Type != DeviceTypes::Joystick )
          continue;
        
        // check if mapped device is this specific joystick
        if( MappedGamepads[ Gamepad ].InstanceID != InstanceID
        ||  MappedGamepads[ Gamepad ].GUID != GUID )
          continue;
        
        // obtain the applicable joystick profile
        auto Position = JoystickProfiles.find( GUID );
        
        if( Position == JoystickProfiles.end() )
          continue;
        
        JoystickMapping* JoystickProfile = Position->second;
        
        // if the command button is mapped to a hat direction
        // check it before any regular controls
        if( JoystickProfile->Command.IsHat() )
          if( HatIndex == JoystickProfile->Command.HatIndex )
            CommandPressed[ Gamepad ] = (bool)(HatDirection & JoystickProfile->Command.HatDirection);
        
        // check the mapped hat directions for directions
        if( JoystickProfile->Left.IsHat() )
          if( HatIndex == JoystickProfile->Left.HatIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Left, (bool)(HatDirection & JoystickProfile->Left.HatDirection) );
        
        if( JoystickProfile->Right.IsHat() )
          if( HatIndex == JoystickProfile->Right.HatIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Right, (bool)(HatDirection & JoystickProfile->Right.HatDirection) );
        
        if( JoystickProfile->Up.IsHat() )
          if( HatIndex == JoystickProfile->Up.HatIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Up, (bool)(HatDirection & JoystickProfile->Up.HatDirection) );
        
        if( JoystickProfile->Down.IsHat() )
          if( HatIndex == JoystickProfile->Down.HatIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Down, (bool)(HatDirection & JoystickProfile->Down.HatDirection) );
        
        // when command is pressed, check only for button combinations
        // (regular button presses are ignored until command is released)
        if( CommandPressed[ Gamepad ] )
        {
            // hold Command + press X = Reset
            if( JoystickProfile->ButtonX.IsHat() )
              if( HatIndex == JoystickProfile->ButtonX.HatIndex )
              {
                  bool IsPressed = (bool)(HatDirection & JoystickProfile->ButtonX.HatDirection);
                  
                  if( IsPressed )
                    Console.Reset();
              }
            
            // hold Command + press L = Save state
            if( JoystickProfile->ButtonL.IsHat() )
              if( HatIndex == JoystickProfile->ButtonL.HatIndex )
              {
                  bool IsPressed = (bool)(HatDirection & JoystickProfile->ButtonL.HatDirection);
                  
                  if( IsPressed )
                  {
                      GUI_SaveState();
                      CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
                  }
              }
            
            // hold Command + press R = Load state
            if( JoystickProfile->ButtonR.IsHat() )
              if( HatIndex == JoystickProfile->ButtonR.HatIndex )
              {
                  bool IsPressed = (bool)(HatDirection & JoystickProfile->ButtonR.HatDirection);
                  
                  if( IsPressed && CommandPressed[ Gamepad ] )
                  {
                      GUI_LoadState();
                      CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
                  }
              }
            
            // hold Command + press Start = Quit emulator
            if( JoystickProfile->ButtonStart.IsHat() )
              if( HatIndex == JoystickProfile->ButtonStart.HatIndex )
              {
                  bool IsPressed = (bool)(HatDirection & JoystickProfile->ButtonStart.HatDirection);
                  
                  if( IsPressed )
                    GlobalLoopActive = false;
              }
        }
        
        // only when command is not pressed check the mapped hat directions for buttons
        else
        {
            if( !JoystickProfile->ButtonA.IsHat() )
              if( HatIndex == JoystickProfile->ButtonA.HatIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonA, (bool)(HatDirection & JoystickProfile->ButtonA.HatDirection) );
            
            if( !JoystickProfile->ButtonB.IsHat() )
              if( HatIndex == JoystickProfile->ButtonB.HatIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonB, (bool)(HatDirection & JoystickProfile->ButtonB.HatDirection) );
            
            if( !JoystickProfile->ButtonX.IsHat() )
              if( HatIndex == JoystickProfile->ButtonX.HatIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonX, (bool)(HatDirection & JoystickProfile->ButtonX.HatDirection) );
            
            if( !JoystickProfile->ButtonY.IsHat() )
              if( HatIndex == JoystickProfile->ButtonY.HatIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonY, (bool)(HatDirection & JoystickProfile->ButtonY.HatDirection) );
            
            if( !JoystickProfile->ButtonL.IsHat() )
              if( HatIndex == JoystickProfile->ButtonL.HatIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonL, (bool)(HatDirection & JoystickProfile->ButtonL.HatDirection) );
            
            if( !JoystickProfile->ButtonR.IsHat() )
              if( HatIndex == JoystickProfile->ButtonR.HatIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonR, (bool)(HatDirection & JoystickProfile->ButtonR.HatDirection) );
            
            if( !JoystickProfile->ButtonStart.IsHat() )
              if( HatIndex == JoystickProfile->ButtonStart.HatIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonStart, (bool)(HatDirection & JoystickProfile->ButtonStart.HatDirection) );
        }
    }
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessJoystickButtonDown( SDL_Event Event )
{
    Uint8 ButtonIndex = Event.jbutton.button;
    Sint32 InstanceID = Event.jbutton.which;
    SDL_Joystick* Joystick = SDL_JoystickFromInstanceID( InstanceID );
    SDL_JoystickGUID GUID = SDL_JoystickGetGUID( Joystick );
    
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        // non-connected gamepads are ignored
        if( !Console.HasGamepad( Gamepad ) )
          continue;
        
        // check if mapped device is a joystick
        if( MappedGamepads[ Gamepad ].Type != DeviceTypes::Joystick )
          continue;
        
        // check if mapped device is this specific joystick
        if( MappedGamepads[ Gamepad ].InstanceID != InstanceID
        ||  MappedGamepads[ Gamepad ].GUID != GUID )
          continue;
        
        // obtain the applicable joystick profile
        auto Position = JoystickProfiles.find( GUID );
        
        if( Position == JoystickProfiles.end() )
          continue;
        
        JoystickMapping* JoystickProfile = Position->second;
        
        // if the command button is mapped to a joystick button
        // check it before any regular controls
        if( JoystickProfile->Command.IsButton() )
          if( ButtonIndex == JoystickProfile->Command.ButtonIndex )
            CommandPressed[ Gamepad ] = true;
        
        // check the mapped buttons for directions
        if( JoystickProfile->Left.IsButton() )
          if( ButtonIndex == JoystickProfile->Left.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Left, true );
          
        if( JoystickProfile->Right.IsButton() )
          if( ButtonIndex == JoystickProfile->Right.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Right, true );
          
        if( JoystickProfile->Up.IsButton() )
          if( ButtonIndex == JoystickProfile->Up.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Up, true );
          
        if( JoystickProfile->Down.IsButton() )
          if( ButtonIndex == JoystickProfile->Down.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Down, true );
          
        // when command is pressed, check only for button combinations
        // (regular button presses are ignored until command is released)
        if( CommandPressed[ Gamepad ] )
        {
            // hold Command + press X = Reset
            if( JoystickProfile->ButtonX.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonX.ButtonIndex )
                Console.Reset();
            
            // hold Command + press L = Save state
            if( JoystickProfile->ButtonL.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonL.ButtonIndex )
              {
                  GUI_SaveState();
                  CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
              }
            
            // hold Command + press R = Load state
            if( JoystickProfile->ButtonR.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonR.ButtonIndex )
              {
                  GUI_LoadState();
                  CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
              }
            
            // hold Command + press Start = Quit emulator
            if( JoystickProfile->ButtonStart.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonStart.ButtonIndex )
                GlobalLoopActive = false;
        }
        
        // only when command is not pressed check the mapped joystick buttons for buttons
        else
        {
            // check the mapped buttons for buttons
            if( JoystickProfile->ButtonA.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonA.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonA, true );
            
            if( JoystickProfile->ButtonB.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonB.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonB, true );
            
            if( JoystickProfile->ButtonX.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonX.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonX, true );
            
            if( JoystickProfile->ButtonY.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonY.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonY, true );
              
            if( JoystickProfile->ButtonL.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonL.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonL, true );
            
            if( JoystickProfile->ButtonR.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonR.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonR, true );
            
            if( JoystickProfile->ButtonStart.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonStart.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonStart, true );
        }
    }
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessJoystickButtonUp( SDL_Event Event )
{
    Uint8 ButtonIndex = Event.jbutton.button;
    Sint32 InstanceID = Event.jbutton.which;
    SDL_Joystick* Joystick = SDL_JoystickFromInstanceID( InstanceID );
    SDL_JoystickGUID GUID = SDL_JoystickGetGUID( Joystick );
    
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        // non-connected gamepads are ignored
        if( !Console.HasGamepad( Gamepad ) )
          continue;
        
        // check if mapped device is a joystick
        if( MappedGamepads[ Gamepad ].Type != DeviceTypes::Joystick )
          continue;
        
        // check if mapped device is this specific joystick
        if( MappedGamepads[ Gamepad ].InstanceID != InstanceID
        ||  MappedGamepads[ Gamepad ].GUID != GUID )
          continue;
        
        // obtain the applicable joystick profile
        auto Position = JoystickProfiles.find( GUID );
        
        if( Position == JoystickProfiles.end() )
          continue;
        
        JoystickMapping* JoystickProfile = Position->second;
        
        // if the command button is mapped to a joystick button
        // check it before any regular controls
        if( JoystickProfile->Command.IsButton() )
          if( ButtonIndex == JoystickProfile->Command.ButtonIndex )
            CommandPressed[ Gamepad ] = false;
        
        // check the mapped buttons for directions
        if( JoystickProfile->Left.IsButton() )
          if( ButtonIndex == JoystickProfile->Left.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Left, false );
          
        if( JoystickProfile->Right.IsButton() )
          if( ButtonIndex == JoystickProfile->Right.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Right, false );
          
        if( JoystickProfile->Up.IsButton() )
          if( ButtonIndex == JoystickProfile->Up.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Up, false );
          
        if( JoystickProfile->Down.IsButton() )
          if( ButtonIndex == JoystickProfile->Down.ButtonIndex )
            Console.SetGamepadControl( Gamepad, GamepadControls::Down, false );
          
        // only when command is not pressed check the mapped buttons for buttons
        if( !CommandPressed[ Gamepad ] )
        {
            if( JoystickProfile->ButtonA.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonA.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonA, false );
            
            if( JoystickProfile->ButtonB.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonB.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonB, false );
            
            if( JoystickProfile->ButtonX.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonX.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonX, false );
            
            if( JoystickProfile->ButtonY.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonY.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonY, false );
              
            if( JoystickProfile->ButtonL.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonL.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonL, false );
            
            if( JoystickProfile->ButtonR.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonR.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonR, false );
            
            if( JoystickProfile->ButtonStart.IsButton() )
              if( ButtonIndex == JoystickProfile->ButtonStart.ButtonIndex )
                Console.SetGamepadControl( Gamepad, GamepadControls::ButtonStart, false );
        }
    }
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessKeyDown( SDL_Event Event )
{
    // don't process automatic key retriggers
    if( Event.key.repeat ) return;
    
    // ignore keypresses when control is pressed,
    // so that keyboard shortcuts will not interfere
    SDL_Keycode KeyCode = Event.key.keysym.sym;
    bool ControlIsPressed = (SDL_GetModState() & KMOD_CTRL);
    if( ControlIsPressed ) return;
    
    // in other cases process the key normally
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        // non-connected gamepads are ignored
        if( !Console.HasGamepad( Gamepad ) )
          continue;
        
        // check if mapped device is the keyboard
        if( MappedGamepads[ Gamepad ].Type != DeviceTypes::Keyboard )
          continue;
        
        // if the command button is mapped to a key
        // check it before any regular controls
        if( KeyboardProfile.Command >= 0 )
          if( KeyCode == KeyboardProfile.Command )
            CommandPressed[ Gamepad ] = true;
        
        // check the mapped keys for directions
        if( KeyCode == KeyboardProfile.Left )
          Console.SetGamepadControl( Gamepad, GamepadControls::Left, true );
          
        if( KeyCode == KeyboardProfile.Right )
          Console.SetGamepadControl( Gamepad, GamepadControls::Right, true );
          
        if( KeyCode == KeyboardProfile.Up )
          Console.SetGamepadControl( Gamepad, GamepadControls::Up, true );
          
        if( KeyCode == KeyboardProfile.Down )
          Console.SetGamepadControl( Gamepad, GamepadControls::Down, true );
          
        // when command is pressed, check only for button combinations
        // (regular button presses are ignored until command is released)
        if( CommandPressed[ Gamepad ] )
        {
            // hold Command + press X = Reset
            if( KeyCode == KeyboardProfile.ButtonX )
              Console.Reset();
            
            // hold Command + press L = Save state
            if( KeyCode == KeyboardProfile.ButtonL )
            {
                GUI_SaveState();
                CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
            }
            
            // hold Command + press R = Load state
            if( KeyCode == KeyboardProfile.ButtonR )
            {
                GUI_LoadState();
                CancelDelayedMessageBox();  // for these combinations inhibit any GUI messages
            }
            
            // hold Command + press Start = Quit emulator
            if( KeyCode == KeyboardProfile.ButtonStart )
              GlobalLoopActive = false;
        }
        
        // only when command is not pressed check the mapped keys for buttons
        else
        {
            if( KeyCode == KeyboardProfile.ButtonA )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonA, true );
            
            if( KeyCode == KeyboardProfile.ButtonB )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonB, true );
            
            if( KeyCode == KeyboardProfile.ButtonX )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonX, true );
            
            if( KeyCode == KeyboardProfile.ButtonY )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonY, true );
              
            if( KeyCode == KeyboardProfile.ButtonL )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonL, true );
            
            if( KeyCode == KeyboardProfile.ButtonR )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonR, true );
            
            if( KeyCode == KeyboardProfile.ButtonStart )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonStart, true );
        }
    }
}

// -----------------------------------------------------------------------------

void GamepadsInput::ProcessKeyUp( SDL_Event Event )
{
    // ignore keypresses when control is pressed,
    // so that keyboard shortcuts will not interfere
    SDL_Keycode KeyCode = Event.key.keysym.sym;
    bool ControlIsPressed = (SDL_GetModState() & KMOD_CTRL);
    if( ControlIsPressed ) return;
    
    // in other cases process the key normally
    for( int Gamepad = 0; Gamepad < Constants::GamepadPorts; Gamepad++ )
    {
        // non-connected gamepads are ignored
        if( !Console.HasGamepad( Gamepad ) )
          continue;
        
        // check if mapped device is the keyboard
        if( MappedGamepads[ Gamepad ].Type != DeviceTypes::Keyboard )
          continue;
        
        // if the command button is mapped to a key
        // check it before any regular controls
        if( KeyboardProfile.Command >= 0 )
          if( KeyCode == KeyboardProfile.Command )
            CommandPressed[ Gamepad ] = false;
        
        // check the mapped keys for directions
        if( KeyCode == KeyboardProfile.Left )
          Console.SetGamepadControl( Gamepad, GamepadControls::Left, false );
          
        if( KeyCode == KeyboardProfile.Right )
          Console.SetGamepadControl( Gamepad, GamepadControls::Right, false );
          
        if( KeyCode == KeyboardProfile.Up )
          Console.SetGamepadControl( Gamepad, GamepadControls::Up, false );
          
        if( KeyCode == KeyboardProfile.Down )
          Console.SetGamepadControl( Gamepad, GamepadControls::Down, false );
          
        // only when command is not pressed check the mapped buttons for buttons
        if( !CommandPressed[ Gamepad ] )
        {
            // check the mapped keys for buttons
            if( KeyCode == KeyboardProfile.ButtonA )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonA, false );
            
            if( KeyCode == KeyboardProfile.ButtonB )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonB, false );
            
            if( KeyCode == KeyboardProfile.ButtonX )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonX, false );
            
            if( KeyCode == KeyboardProfile.ButtonY )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonY, false );
              
            if( KeyCode == KeyboardProfile.ButtonL )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonL, false );
            
            if( KeyCode == KeyboardProfile.ButtonR )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonR, false );
            
            if( KeyCode == KeyboardProfile.ButtonStart )
              Console.SetGamepadControl( Gamepad, GamepadControls::ButtonStart, false );
        }
    }
}
