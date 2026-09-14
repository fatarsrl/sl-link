/*
 ==============================================================================
 
 SysexComponent.cpp
 Created: June 2024
 Author: Alessandro Petrolati
 SL - Extended Controller API
 STUDIOLOGIC/FATAR Srl
 alessandro.petrolati@studiologic-music.com
 www.studiologic-music.com
 
 ==============================================================================
 */

#include "SysexComponent.h"

constexpr uint8_t FATAR_SYSEX_ID[3] { 0x00, 0x20, 0x1A };
constexpr uint8_t PRODUCT_ID = 0x16;
constexpr uint8_t REMOTE_HOST_ID = 0x01; // 0x01 NumaPlayer; 0x02 Camelot; 0x03 MyDevice etc.
constexpr uint8_t REMOTE_DEVICE_ID = 0x00;
constexpr uint8_t DEVICE_NUMBER = 22;
constexpr char SL_MODEL[3][6] = {"88GT\0", "88\0\0\0", "73\0\0\0"};
const String MY_DEVICE_NAME = "MY DEVICE";

#define BASE_MESSAGE {FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID }

SysexComponent::SysexComponent()
: audioSetupComp(audioDeviceManager, 0, 0, 0, 0, true, true, false, false)
{
    addAndMakeVisible(audioSetupComp);
    
    MessageManager::callAsync([&]() mutable
                              {
        deviceName = String();
        audioDeviceManager.addMidiInputDeviceCallback({}, this);
        audioDeviceManager.initialise(0, 0, nullptr, true, deviceName, nullptr);
    });

    deviceStatus.assign(DEVICE_NUMBER, DEVICE_UNIDENTIFIED);
    firmwareVersion.fill(0);
    SL_model = 0;
    
    startTimer(TIMER_MIDI_PORT, 1500);
    startTimer(TIMER_MIDI_OUT, 1);
    startTimer(TIMER_MIDI_IN, 1);
}

SysexComponent::~SysexComponent()
{
    audioDeviceManager.removeMidiInputDeviceCallback({}, this);
    
    stopTimer(TIMER_MIDI_PORT);
    stopTimer(TIMER_IDENTITY);
    stopTimer(TIMER_MIDI_OUT);
    stopTimer(TIMER_MIDI_IN);
    
    // Clear MIDI output queue
    queueOut.clear();
    
    // Send logout message and flush pendin MIDI
    logoutRequest();
    
    // Flush MIDI queue directly to output, without timer
    for (auto sysMsg : queueOut)
    {
        MidiOutput* mOut = audioDeviceManager.getDefaultMidiOutput();
        if(mOut) mOut->sendMessageNow(sysMsg);
    }
}

void SysexComponent::paint(Graphics& g)
{
    g.fillAll(Colours::dimgrey);
    
    g.setColour(Colours::black);
    g.setFont(20);
    g.drawText("The IN/OUT ports are automatically selected.", 10, getHeight()-30, getWidth()-20, 20, Justification::centred);
}

void SysexComponent::resized()
{
    audioSetupComp.setBounds(0, 0, 500, 500);
}

void SysexComponent::sendIdentificationRequest(unsigned short deviceNum)
{
    // Start with the manufacturer ID
    std::vector<uint8_t> sysexMessage = { FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID };

    if (deviceID.size() < deviceNum + 1)
    {
        std::array<uint8_t,2> DID = { juce::Random::getSystemRandom().nextInt() & 0x7F, juce::Random::getSystemRandom().nextInt() & 0x7F };
        deviceID.push_back(DID);
    }

    //if (deviceNum == DEVICE_NUMBER - 1) deviceNum = 0;

    // Every time send a different DeviceID
    sysexMessage.push_back(deviceID[deviceNum][0]);
    sysexMessage.push_back(deviceID[deviceNum][1]);

    // tipo item System Login
    sysexMessage.push_back(ITEM_IDENTIFICATION);

    /* function:
     0 → login request,
     1 → login confirmation,
     2 → logout request,
     3 → logout confirmation,
     4 → standby notification (app is connected but can’t drive SL),
     5 → restart notification (app can restart its activity but first it must do a complete display refresh)
     6 → login recall (login with icon stored in the RAM)
     7 → send icon
     8 → icon ack
     9 → icon nack
     */
    sysexMessage.push_back(IDENTIFICATION_REQUEST);

    // Append the DeviceID for reference
    String text = MY_DEVICE_NAME + " " + String(deviceNum);

    // Cycles between 20 DeviceIDs
    //deviceNum = (deviceNum + 1) % DEVICE_NUMBER;


    // caratteri della stringa
    for (char c : text)
    {
        sysexMessage.push_back(static_cast<uint8_t>(c));
    }

    // terminatore di stringa
    sysexMessage.push_back(0x00);

    // Making a sysex message, it means to prepend 0xf0 and append 0xf7
    MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));

    // Send the message to the MIDI output
    sendMidiMessage(sysMsg);
}

void SysexComponent::sendIdentity(unsigned short deviceNum)
{
   
    // Start with the manufacturer ID
	std::vector<uint8_t> sysexMessage = { FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID };

	// Every time send a different DeviceID
	sysexMessage.push_back(deviceID[deviceNum][0]);
	sysexMessage.push_back(deviceID[deviceNum][1]);

    // tipo item System Login
    sysexMessage.push_back(ITEM_SYSTEM_SYSTEM);
    
    /* function:
     0 → login request,
     1 → login confirmation,
     2 → logout request,
     3 → logout confirmation,
     4 → standby notification (app is connected but can’t drive SL),
     5 → restart notification (app can restart its activity but first it must do a complete display refresh)
     6 → login recall (login with icon stored in the RAM)
     7 → send icon 
     8 → icon ack 
     9 → icon nack 
     */
    sysexMessage.push_back(SYSTEM_LOGIN_REQUEST);
    
	// Append the DeviceID for reference
 //   String text = MY_DEVICE_NAME + " " + String(app);

	//// Cycles between 20 DeviceIDs
	//app = (app + 1) % DEVICE_NUMBER;

 //   
 //   // caratteri della stringa
 //   for (char c : text)
 //   {
 //       sysexMessage.push_back(static_cast<uint8_t>(c));
 //   }
 //   
 //   // terminatore di stringa
 //   sysexMessage.push_back(0x00);
    
    // Making a sysex message, it means to prepend 0xf0 and append 0xf7
    MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));
    
    // Send the message to the MIDI output
    sendMidiMessage(sysMsg);
}

void SysexComponent::sendVolumeRequest()
{
    std::vector<uint8_t> sysexMessage = BASE_MESSAGE;//{ FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID };

    // Append the connected DeviceID
    sysexMessage.push_back(connectedDeviceID[0]);
    sysexMessage.push_back(connectedDeviceID[1]);

    sysexMessage.push_back(ITEM_VOLUME);
    sysexMessage.push_back(0);

    MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));

    // Send the message to the MIDI output
    sendMidiMessage(sysMsg);
    DBG("VOLUME REQUEST SENT");
}

void SysexComponent::sendVolume(uint8_t volume, uint8_t mute)
{
    std::vector<uint8_t> sysexMessage = BASE_MESSAGE;//{ FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID };

    // Append the connected DeviceID
    sysexMessage.push_back(connectedDeviceID[0]);
    sysexMessage.push_back(connectedDeviceID[1]);

    sysexMessage.push_back(ITEM_VOLUME);
    sysexMessage.push_back(1);

    sysexMessage.push_back(volume);
    sysexMessage.push_back(mute);

    MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));

    // Send the message to the MIDI output
    sendMidiMessage(sysMsg);
    DBG("VOLUME REQUEST SENT");
}

void SysexComponent::sendIcon(uint8_t packet_num)
{
	// Start with the header with  fixed HostID
    std::vector<uint8_t> sysexMessage = BASE_MESSAGE;//{ FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID };

	// Append the connected DeviceID
	sysexMessage.push_back(connectedDeviceID[0]);
	sysexMessage.push_back(connectedDeviceID[1]);

	sysexMessage.push_back(ITEM_SYSTEM_SYSTEM);
	sysexMessage.push_back(SYSTEM_SEND_ICON);
	sysexMessage.push_back(packet_num);

	// Based on the packet number we choose the starting row of the image
	const uint16_t* slice = &(Icons[(connectedDeviceIDX+iconOffset)%10][32 * packet_num * 2]);
	
	for (uint16_t i = 0; i < (2*32); i++)
	{
		uint8_t msb = slice[i] >> 14;
		uint8_t mmsb = (slice[i] >> 7) & 0x7F;
		uint8_t lsb = slice[i] & 0x7F;

		sysexMessage.push_back(msb);
		sysexMessage.push_back(mmsb);
		sysexMessage.push_back(lsb);
	}

	// Making a sysex message, it means to prepend 0xf0 and append 0xf7
	MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));

	// Send the message to the MIDI output
	sendMidiMessage(sysMsg);
	DBG("---- Icon " + String(packet_num) + " sent----");
}

void SysexComponent::sendMidiMessage(const MidiMessage& sysMsg)
{
    queueOut.push_back(sysMsg);
}

void SysexComponent::logoutRequest()
{
    // Start with the header
	std::vector<uint8_t> sysexMessage = BASE_MESSAGE;//{ FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID, REMOTE_HOST_ID };
	sysexMessage.push_back(connectedDeviceID[0]);
	sysexMessage.push_back(connectedDeviceID[1]);
    // codice per identificare un messaggio di sistema
    sysexMessage.push_back(ITEM_SYSTEM_SYSTEM);
    
    // function: logout request
    sysexMessage.push_back(SYSTEM_LOGOUT_REQUEST);
    
    // Making a sysex message, it means to prepend 0xf0 and append 0xf7
    MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));
    
    // Send the message to the MIDI output
    MidiOutput* mOut = audioDeviceManager.getDefaultMidiOutput();
    if (mOut)
    {
        mOut->sendMessageNow(sysMsg);
    }
}

#pragma mark -
#pragma mark CALLBACKs
void SysexComponent::handleIncomingMidiMessage(MidiInput* source, const MidiMessage& message)
{
    // Il MIDI input, come l'output, è gestito da una coda temporizzata
    queueIn.push_back(message);
}

void SysexComponent::manageLogin()
{
    static int deviceNum = 0;

    switch (deviceStatus[deviceNum])
    {
    case DEVICE_UNIDENTIFIED:
        sendIdentificationRequest(deviceNum);
        DBG("IDENTIFICATION REQUEST, DEVICE " + String(deviceNum) + ", ID#1=" + String(deviceID[deviceNum][0]) + " ID#2=" + String(deviceID[deviceNum][1]));
        break;
    case DEVICE_IDENTIFIED:
        sendIdentity(deviceNum);
        break;
    default:
        break;
    }
    deviceNum = (deviceNum + 1)%DEVICE_NUMBER;
}

void SysexComponent::timerCallback(int timerID)
{
    static unsigned short wait = 0;
    switch (timerID)
    {
        case TIMER_IDENTITY:
        {
            if (wait < 10)
            {
                wait++;
                return;
            }
            manageLogin();
        }
            break;
            
        case TIMER_MIDI_PORT:
        {
            if(midiInputConnected && midiOutputConnected) {
                stopTimer(TIMER_MIDI_PORT);
                startTimer(TIMER_IDENTITY, 200);
                return;
			}

            /* Select SL default MIDI port */
            //  MIDI INPUT
            Array<MidiDeviceInfo> itemsIn = MidiInput::getAvailableDevices();
            for (auto item : itemsIn)
            {
                if (item.name == LINK_PORT_IN)
                {
                    if (!audioDeviceManager.isMidiInputDeviceEnabled(item.identifier))
                    {
                        DBG("Connect MIDI Input: " << LINK_PORT_IN);
                        audioDeviceManager.setMidiInputDeviceEnabled(item.identifier, true);
						midiInputConnected = true;
                    }
                }
            }
            
            //  MIDI OUTPUT
            Array<MidiDeviceInfo> itemsOut = MidiOutput::getAvailableDevices();
            for (auto item : itemsOut)
            {
                if (item.name == LINK_PORT_OUT)
                {
                    if (item.identifier != audioDeviceManager.getDefaultMidiOutputIdentifier())
                    {
                        DBG("Connect MIDI Output: " << LINK_PORT_OUT);
                        audioDeviceManager.setDefaultMidiOutputDevice(item.identifier);
                        midiOutputConnected = true;
                    }
                }
            }

        }
            break;
            
        case TIMER_MIDI_OUT:
        {
            if (queueOut.size() > 0)
            {
                MidiMessage sysMsg = queueOut.front();
                queueOut.erase(queueOut.begin());
                
                MidiOutput* mOut = audioDeviceManager.getDefaultMidiOutput();
                if (mOut) mOut->sendMessageNow(sysMsg);
            }
        }
            break;
            
        case TIMER_MIDI_IN:
        {
            if (queueIn.size() > 0)
            {
                MidiMessage sysMsg = queueIn.front();
                queueIn.erase(queueIn.begin());
                parseMidiInput(sysMsg);
            }
        }
            break;

        case TIMER_MASTER_VOLUME:
        {
            if (displayVolume)
            {
                displayVolume = false;
                drawScreen();
                updateScreen();
            }
            stopTimer(TIMER_MASTER_VOLUME);
        }
        break;
    }
}

void SysexComponent::parseMidiInput(const MidiMessage& message)
{
    // Check if the message is a system exclusive (SysEx) message
    if (!message.isSysEx()) return;
    
    // Ensure the SysEx data size is sufficient
    if (message.getSysExDataSize() < 7) return;
    
    // Extract the SysEx data
    uint8_t fatar1 =	message.getSysExData()[0];
    uint8_t fatar2 =	message.getSysExData()[1];
    uint8_t fatar3 =	message.getSysExData()[2];
    uint8_t prodId =	message.getSysExData()[3];
    uint8_t deviceID1 =	message.getSysExData()[4];
    uint8_t deviceID2 =	message.getSysExData()[5];
    
    // Verify the identity of the message
    if (fatar1		!= FATAR_SYSEX_ID[0] ||
        fatar2		!= FATAR_SYSEX_ID[1] ||
        fatar3		!= FATAR_SYSEX_ID[2] ||
        prodId		!= PRODUCT_ID  ) return;
    
    // Extract specific elements of the message
    uint8_t item_type = message.getSysExData()[6];
    uint8_t item_function = message.getSysExData()[7];
    uint8_t data = message.getSysExData()[8];
    
    if (item_function == SYSTEM_LOGIN_CONFIRMATION || item_function == SYSTEM_LOGIN_RECALL)
    {
        auto it = std::find(deviceID.begin(), deviceID.end(), std::array<uint8_t, 2>{deviceID1, deviceID2});

        if (it == deviceID.end()) return;

        connectedDeviceIDX = std::distance(deviceID.begin(), it);
        connectedDeviceID[0] = deviceID1;
        connectedDeviceID[1] = deviceID2;

    }
    // Handle the message elements based on their ID
    switch (item_type)
    {
        case ITEM_IDENTIFICATION:
            handleIdentificationMessage(item_function, data, message);

            break;
        case ITEM_SYSTEM_SYSTEM:
            // Handle system messages
            handleSystemMessage(item_function, data, message);
            break;
            
        case ITEM_BUTTON:
            // Handle button messages
            handleButtonMessage(item_function, data);
            break;
            
        case ITEM_ENCODER:
            // Handle encoder messages
            handleEncoderMessage(item_function, data);
            break;

        case ITEM_VOLUME:
			if (item_function) return;                              // SLMK2 does not send volume change notifications, only a request response
            masterVolume.volume = message.getSysExData()[8];
            masterVolume.mute = message.getSysExData()[9];
            DBG("volume received: " + String(masterVolume.volume) + ", mute: " + (masterVolume.mute ? "true" : "false")); // + masterVolume.volume, "mute: " + masterVolume.mute ? "true" : "false"
            break;
    }
}

void SysexComponent::takeControl()
{ 
    displayVolume = false;
    drawScreen();
    updateScreen();
	sendVolumeRequest();
}

void SysexComponent::drawScreen()
{
	CLEAR_LCD();

	PLOT_RECT(0, 0, LCD_WIDTH, 100,
		155, 127, 64);
	PLOT_TEXT("Hello device " + String(connectedDeviceIDX) + ", turn encoder 1 or A", 10, 40, 300, TEXT_ALIGN_CENTER, TEXT_SIZE_MIDDLE,
		0, 0, 0,
		155, 127, 64);

	PLOT_RECT( 10, 120, 300, 28,
		11, 111, 111);

    PLOT_TEXT("Fimrware " + String(firmwareVersion[0]) + "." + String(firmwareVersion[1]) + "." + String(firmwareVersion[2]) + ", SL" + SL_MODEL[SL_model],
        10, 210, 300, TEXT_ALIGN_LEFT, TEXT_SIZE_SMALL,
        0, 0, 0,
        155, 127, 64);

    PLOT_BITMAP(277, 178, 0x7F, 0, 0, 0, 0, 0, 0, 0);
}

void SysexComponent::updateScreen()
{
    PLOT_TEXT(String(myEncoderValue), 140, 120, 40, TEXT_ALIGN_CENTER, TEXT_SIZE_BIG,
        0, 0, 0,
        11, 111, 111);

    // Maps from [-6, 6] to [0, 12] (i.e. Knob's IIDX)
    int imageIndex = (myEncoderValue + 6);

    PLOT_BITMAP((LCD_WIDTH / 2) - 30,
        150,//LCD_HEIGHT-60,
        IMG_KNOB_CENTERED,
        imageIndex,
        255, 0, 0,
        0, 0, 0);
}

void SysexComponent::drawVolume()
{
    PLOT_RECT(15, 15, LCD_WIDTH - 30, LCD_HEIGHT - 30,
        0, 0, 0);

    PLOT_RECT(15, 15, LCD_WIDTH - 30, 1,
        127, 127, 127);
    PLOT_RECT(15, LCD_HEIGHT - 30, LCD_WIDTH - 30, 1,
        0, 0, 0);
    PLOT_RECT(15, 15, 1, LCD_HEIGHT - 30,
        0, 0, 0);
    PLOT_RECT(LCD_WIDTH - 30, 15, 1, LCD_HEIGHT - 30,
        0, 0, 0);

    PLOT_TEXT("MASTER VOLUME", 16, 20, LCD_WIDTH - 32, TEXT_ALIGN_CENTER, TEXT_SIZE_MIDDLE,
        255, 255, 255,
        0, 0, 0);
}

void SysexComponent::updateVolume()
{
    int imageIndex = (masterVolume.volume * 12) / 100;
    
    Colour masterColor = masterVolume.mute ? Colour(180,180,180) : Colour(255, 255, 255);
    PLOT_TEXT(String(masterVolume.volume), 16, 40, LCD_WIDTH - 32, TEXT_ALIGN_CENTER, TEXT_SIZE_MIDDLE,
        masterColor.getRed(), masterColor.getGreen(), masterColor.getBlue(),
        0, 0, 0);

    PLOT_BITMAP((LCD_WIDTH / 2) - 30,
        150,//LCD_HEIGHT-60,
        IMG_KNOB_NORMAL,
        imageIndex,
        masterColor.getRed(), masterColor.getGreen(), masterColor.getBlue(),
        0, 0, 0);
}

void SysexComponent::handleIdentificationMessage(uint8_t item_num, uint8_t item_val, const MidiMessage& message)//   uint8_t deviceID1, uint8_t deviceID2)
{
    std::array<uint8_t, 2> device{ message.getSysExData()[4], message.getSysExData()[5] };
    auto it = std::find(deviceID.begin(), deviceID.end(), device);

    if (it == deviceID.end()) return;

    uint8_t idx = std::distance(deviceID.begin(), it);

    switch (item_num)
    {
    case IDENTIFICATION_APPROVED:
        deviceStatus[idx] = DEVICE_IDENTIFIED;
        DBG("DEVICE IDX=" + String(idx) + " APPROVED");

        firmwareVersion[0] = message.getSysExData()[8];
        firmwareVersion[1] = message.getSysExData()[9];
        firmwareVersion[2] = message.getSysExData()[10];
        SL_model = message.getSysExData()[11];

        break;

    case IDENTIFICATION_REJECTED:
        if (deviceStatus[idx] != DEVICE_IDENTIFIED)
        {
            deviceStatus[idx] = DEVICE_REJECTED;
        }
        /*else if(idx == 0)
        {
            deviceStatus[DEVICE_NUMBER - 1] = DEVICE_REJECTED;
        }*/

        DBG("DEVICE IDX=" + String(idx) + " REJECTED. REASON=" + String(item_val) + "(ID#1=" + String(device[0]) + ", ID#2=" + String(device[1]) + ")");

        break;
    }
}

void SysexComponent::handleSystemMessage(uint8_t item_num, uint8_t item_val, MidiMessage msg )
{
    switch (item_num)
    {
        case SYSTEM_LOGIN_REQUEST:
            DBG("login request");
            break;
            
		case SYSTEM_RESTART:
			DBG("restart notification");
			takeControl();
			break;

		case SYSTEM_LOGIN_RECALL:
			DBG("login recall");
            takeControl();
			break;

        case SYSTEM_LOGIN_CONFIRMATION:
            DBG("login confirmation");
			sendIcon(0);
            // update LCD
            
            //LED_RGB(LED_RGB_1, COLOUR_ORANGE);
                     /* 155, 127, 64);
            PLOT_TEXT("Hello, turn encoder 1", 10, 40, 300, TEXT_ALIGN_CENTER, TEXT_SIZE_MIDDLE,
                      0, 0, 0,
                      155, 127, 64);*/
            //LED_RGB(LED_RGB_1, COLOUR_ORANGE);
            break;
            
        case SYSTEM_LOGOUT_REQUEST:
            DBG("logout request");
            // clean up
            break;
            
        case SYSTEM_LOGOUT_CONFIRM:
            DBG("logout confirmation");

		case SYSTEM_ICON_ACK:
			DBG("icon ack " + String(item_val));
			if (item_val < 15)
				sendIcon(item_val + 1);
			else
                takeControl();
			break;

		case SYSTEM_ICON_NACK:
			DBG("icon ack " + String(item_val));
			sendIcon(item_val);
			break;
    }
}

void SysexComponent::handleButtonMessage(uint8_t item_num, uint8_t item_val)
{
    switch (item_num)
    {
        case JOYSTICK_BUTTON_MAIN:
            if (item_val == 1)
            {
                DBG("JOYSTICK PUSH");
            }
            else if (item_val == 2)
            {
                DBG("JOYSTICK LONG PUSH");
            }
            break;
            
        case APPLY_BUTTON:
            if (item_val == 1)
            {
                DBG("APPLY_BUTTON PUSH");
            }
            else if (item_val == 2)
            {
                DBG("APPLY_BUTTON LONG PUSH");
            }
            break;
            
        case ENCODER_BUTTON_1:
            if (item_val == 1)
            {
                DBG("ENCODER_BUTTON_1 PUSH");
            }
            else if (item_val == 2)
            {
                DBG("ENCODER_BUTTON_1 LONG PUSH");
            }
            break;
            
        case SELECT_ZOOM_BUTTON_1:
            if (item_val == 1)
            {
                DBG("SELECT_ZOOM_BUTTON_1 PUSH");
                iconOffset++;
                sendIcon(0);
            }
            else if (item_val == 2)
            {
                DBG("SELECT_ZOOM_BUTTON_1 LONG PUSH");
            }
            break;
        case SELECT_ZOOM_BUTTON_2:
            if (item_val == 1)
            {
                DBG("SELECT_ZOOM_BUTTON_2 PUSH");
                iconOffset--;
                sendIcon(0);
            }
            else if (item_val == 2)
            {
                DBG("SELECT_ZOOM_BUTTON_2 LONG PUSH");
            }
            break;
        case A_BUTTON:
            if (!displayVolume)
            {
                drawVolume();
                displayVolume = true;
            }
			masterVolume.mute = !masterVolume.mute;
            sendVolume(masterVolume.volume, masterVolume.mute);
            updateVolume();
            if (isTimerRunning(TIMER_MASTER_VOLUME)) stopTimer(TIMER_MASTER_VOLUME);
            startTimer(TIMER_MASTER_VOLUME, 2000);
            break;
    }
}

void SysexComponent::handleEncoderMessage(uint8_t item_num, uint8_t item_val)
{
	DBG("Encoder message received");
    switch (item_num)
    {
    case ENCODER_1:
        {
            if (displayVolume)
            {
                drawScreen();
                displayVolume = false;
            }
            int relativeTick = item_val - 64;
            myEncoderValue += relativeTick;
            myEncoderValue = std::clamp(myEncoderValue, -6, 6);
            DBG(myEncoderValue);

            PLOT_TEXT(String(myEncoderValue), 140, 120, 40, TEXT_ALIGN_CENTER, TEXT_SIZE_BIG,
                0, 0, 0,
                11, 111, 111);

            // Maps from [-6, 6] to [0, 12] (i.e. Knob's IIDX)
            int imageIndex = (myEncoderValue + 6);

            PLOT_BITMAP((LCD_WIDTH / 2) - 30,
                150,//LCD_HEIGHT-60,
                IMG_KNOB_CENTERED,
                imageIndex,
                255, 0, 0,
                0, 0, 0);
        }
        break;
    case ENCODER_A:
        if (!displayVolume)
        {
            drawVolume();
            displayVolume = true;
        }
		masterVolume.volume = std::clamp(masterVolume.volume + item_val - 64, 0, 100);
		sendVolume(masterVolume.volume, masterVolume.mute);
        updateVolume();
        if (isTimerRunning(TIMER_MASTER_VOLUME)) stopTimer(TIMER_MASTER_VOLUME);
        startTimer(TIMER_MASTER_VOLUME, 2000);
        break;
    case JOYSTICK_ENCODER:
        DBG("JOYSTICK_ENCODER");
        break;
    }
}

#pragma mark -
#pragma mark Send Sysex to SL
void SysexComponent::LED_RGB(uint8_t num, uint8_t r, uint8_t g, uint8_t b, uint8_t brigh)
{
	// Convert from 8 8 8 to 7 7 7
	std::vector<uint8_t> sysexMessage = BASE_MESSAGE;
	sysexMessage.push_back(connectedDeviceID[0]);
	sysexMessage.push_back(connectedDeviceID[1]);
	b = b >> 1;

	// Start with the manufacturer ID

	// tipo item
	sysexMessage.push_back(ITEM_LED_RGB);

	// numero item
	sysexMessage.push_back(num);

	//  Colours RGB
	sysexMessage.push_back(r);
	sysexMessage.push_back(g);
	sysexMessage.push_back(b);

	// luminosità
	sysexMessage.push_back(brigh);

	// Making a sysex message, it means to prepend 0xf0 and append 0xf7
	MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));

	// Send the message to the MIDI output
	sendMidiMessage(sysMsg);
}

void SysexComponent::LED_WHITE(uint8_t num, uint8_t state)
{
    // Start with the manufacturer ID
    std::vector<uint8_t> sysexMessage { FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID, REMOTE_HOST_ID };
    
    // tipo di item: led
    sysexMessage.push_back(ITEM_LED);
    
    // numero di led
    sysexMessage.push_back(num);
    
    // stato del led: 0 = spento, 1 = acceso
    sysexMessage.push_back(state);
    
    // Making a sysex message, it means to prepend 0xf0 and append 0xf7
    MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));
    
    // Send the message to the MIDI output
    sendMidiMessage(sysMsg);
}

void SysexComponent::PLOT_TEXT(String text,
                               uint16_t x,
                               uint16_t y,
                               uint16_t width,
                               uint8_t txIndent,
                               uint8_t fontSize,
                               uint8_t r_fore, uint8_t g_fore, uint8_t b_fore,
                               uint8_t r_back, uint8_t g_back, uint8_t b_back)
{
    // Convert from 8 8 8 to 7 7 7
	r_fore = r_fore >> 1;
	g_fore = g_fore >> 1;
	b_fore = b_fore >> 1;

	r_back = r_back >> 1;
	g_back = g_back >> 1;
	b_back = b_back >> 1;
    
	std::vector<uint8_t> sysexMessage = BASE_MESSAGE;
	sysexMessage.push_back(connectedDeviceID[0]);
	sysexMessage.push_back(connectedDeviceID[1]);
    b_back = b_back >> 1;
    
    // tipo di item: display LCD
    sysexMessage.push_back(ITEM_LCD);
    
    // function: 0 = scrivi testo
    sysexMessage.push_back(0x00);
    
    // coordinata x LSB MSB
    MsbLsb X = get7BitMsbLsb(x);
    sysexMessage.push_back(X.msb);
    sysexMessage.push_back(X.lsb);
    
    // coordinata y LSB MSB
    MsbLsb Y = get7BitMsbLsb(y);
    sysexMessage.push_back(Y.msb);
    sysexMessage.push_back(Y.lsb);
    
    // width LSB MSB
    // 0 = segue solo la lunghezza del testo,
    // evita il drawing del background rect
    MsbLsb W = get7BitMsbLsb(width);
    sysexMessage.push_back(W.msb);
    sysexMessage.push_back(W.lsb);
    
    // allineamento: SEE text_indent enumerator
    sysexMessage.push_back(txIndent);
    
    // font size: SEE text_font enumerator
    sysexMessage.push_back(fontSize);
    
    //  Colours RGB
    sysexMessage.push_back(r_fore);
    sysexMessage.push_back(g_fore);
    sysexMessage.push_back(b_fore);
    
    sysexMessage.push_back(r_back);
    sysexMessage.push_back(g_back);
    sysexMessage.push_back(b_back);
    
    // caratteri della stringa
    for (char c : text)
    {
        sysexMessage.push_back(static_cast<uint8_t>(c));
    }
    
    // terminatore di stringa
    sysexMessage.push_back(0x00);
    
    // Making a sysex message, it means to prepend 0xf0 and append 0xf7
    MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));
    
    // Send the message to the MIDI output
    sendMidiMessage(sysMsg);
}

void SysexComponent::PLOT_RECT(uint16_t x,
                               uint16_t y,
                               uint16_t w,
                               uint16_t h,
                               uint8_t r, uint8_t g, uint8_t b
                               )
{
    // Convert from 8 8 8 to 7 7 7
	r = r >> 1;
	g = g >> 1;
	b = b >> 1;

	std::vector<uint8_t> sysexMessage = BASE_MESSAGE;
	sysexMessage.push_back(connectedDeviceID[0]);
	sysexMessage.push_back(connectedDeviceID[1]);
    b = b >> 1;
    
    // tipo di item: display LCD
    sysexMessage.push_back(ITEM_LCD);
    
    //  function: 2 = disegna rettangolo
    sysexMessage.push_back(0x02);
    
	// coordinata x LSB MSB
	MsbLsb X = get7BitMsbLsb(x);
	sysexMessage.push_back(X.msb);
	sysexMessage.push_back(X.lsb);

	// coordinata y LSB MSB
	MsbLsb Y = get7BitMsbLsb(y);
	sysexMessage.push_back(Y.msb);
	sysexMessage.push_back(Y.lsb);

	// coordinata w LSB MSB
	MsbLsb W = get7BitMsbLsb(w);
	sysexMessage.push_back(W.msb);
	sysexMessage.push_back(W.lsb);

	// coordinata h LSB MSB
	MsbLsb H = get7BitMsbLsb(h);
	sysexMessage.push_back(H.msb);
	sysexMessage.push_back(H.lsb);

	// colore: RGB
	sysexMessage.push_back(r);
	sysexMessage.push_back(g);
	sysexMessage.push_back(b);

	// Making a sysex message, it means to prepend 0xf0 and append 0xf7
	MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));

	// Send the message to the MIDI output
	sendMidiMessage(sysMsg);
}

void SysexComponent::PLOT_BITMAP(uint16_t x,
                                 uint16_t y,
                                 uint8_t bmp_gdx,
                                 uint8_t bmp_idx,
                                 uint8_t r_fore, uint8_t g_fore, uint8_t b_fore,
                                 uint8_t r_back, uint8_t g_back, uint8_t b_back)
{
    // Convert from 8 8 8 to 7 7 7
	r_fore = r_fore >> 1;
	g_fore = g_fore >> 1;
	b_fore = b_fore >> 1;

	r_back = r_back >> 1;
	g_back = g_back >> 1;
	b_back = b_back >> 1;
    
    std::vector<uint8_t> sysexMessage = BASE_MESSAGE; //{FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID,REMOTE_HOST_ID};
	sysexMessage.push_back(connectedDeviceID[0]);
	sysexMessage.push_back(connectedDeviceID[1]);
    
    // tipo di item: display LCD
    sysexMessage.push_back(ITEM_LCD);
    
    //  function: 3 = disegna bitmap
    sysexMessage.push_back(0x03);
    
	// coordinata x LSB MSB
	MsbLsb X = get7BitMsbLsb(x);
	sysexMessage.push_back(X.msb);
	sysexMessage.push_back(X.lsb);

	// coordinata y LSB MSB
	MsbLsb Y = get7BitMsbLsb(y);
	sysexMessage.push_back(Y.msb);
	sysexMessage.push_back(Y.lsb);

	// Bitmap Group index, see Appendix A
	sysexMessage.push_back(bmp_gdx);

	// Bitmap Icon index, see Appendix A
	sysexMessage.push_back(bmp_idx);

	//  Colours RGB
	sysexMessage.push_back(r_fore);
	sysexMessage.push_back(g_fore);
	sysexMessage.push_back(b_fore);

	sysexMessage.push_back(r_back);
	sysexMessage.push_back(g_back);
	sysexMessage.push_back(b_back);

	// Making a sysex message, it means to prepend 0xf0 and append 0xf7
	MidiMessage sysMsg = MidiMessage::createSysExMessage(sysexMessage.data(), int(sysexMessage.size()));

	// Send the message to the MIDI output
	sendMidiMessage(sysMsg);
}

void SysexComponent::CLEAR_LCD(uint8_t r, uint8_t g, uint8_t b)
{
    // Convert from 8 8 8 to 7 7 7
	std::vector<uint8_t> sysexMessage = BASE_MESSAGE; // { FATAR_SYSEX_ID[0], FATAR_SYSEX_ID[1], FATAR_SYSEX_ID[2], PRODUCT_ID, REMOTE_HOST_ID };
	sysexMessage.push_back(connectedDeviceID[0]);
	sysexMessage.push_back(connectedDeviceID[1]);

    // tipo di item: display LCD
    sysexMessage.push_back(ITEM_LCD);
    
    // function: 1 = cancella tutto il display
    sysexMessage.push_back(0x01);
    
    // colore: RGB
    sysexMessage.push_back(r);
    sysexMessage.push_back(g);
    sysexMessage.push_back(b);
    
    // Making a sysex message, it means to prepend 0xf0 and append 0xf7

    PLOT_BITMAP(277, 197, 0x7F, 0,
                0, 0, 0,
                0, 0, 0);
}
