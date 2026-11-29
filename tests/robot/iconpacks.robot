*** Settings ***
Documentation     Icon-pack window shots: the real app restarted under each
...               icon pack (fluent, legacy, papirus, papirus-color, wincolor), one
...               self-chat open, deterministic window placement, Main + Chat
...               widget shots plus a whole-desktop capture per pack.
...               Shots are saved, never compared (clocks, fonts and native
...               decorations float per OS) — visual QA for the SVG deploy
...               path. The missing-plugin gate lives in the unit test
...               (tst_iconprovider absolute 32px/DPR asserts); this suite
...               only proves what the user actually sees. No messages are
...               sent, so no history leaks into other suites sharing HOME.
...               Run with an isolated HOME, e.g.:
...               HOME=/tmp/shots-icons DISPLAY=:99 robot tests/robot/iconpacks.robot
Resource          common.resource
Suite Teardown    Reset Iconpack Stand
# No Test Teardown: each case closes the app itself (Close LMC kills its
# chats with it); Close All Chats here would run without an agent and
# fail the teardown after every pack.


*** Keywords ***
Reset Iconpack Stand
    [Documentation]    Close the app and reseed the fluent config (no pack):
    ...    Seed App Config rewrites the ini, so the leftover
    ...    Appearance/IconPack of the last pack does not leak into later
    ...    suites sharing this HOME. The live Windows store needs a
    ...    separate wipe (see Clear Live Iconpack). Guarded: teardown
    ...    must not mask test results.
    Run Keyword And Ignore Error    Close LMC
    Run Keyword And Ignore Error    Seed App Config    ${SELF_PEER}
    Run Keyword And Ignore Error    Clear Live Iconpack

Clear Live Iconpack
    [Documentation]    Remove Appearance/IconPack from the live Windows
    ...    store (%APPDATA%/LAN Messenger/LAN Messenger.ini): /config=
    ...    imports land there, and reseeding the HOME file does not touch
    ...    it. Only the pack key goes, identity (User/Name) stays, so
    ...    later suites sharing APPDATA start from the fluent pack.
    ...    No-op off Windows (APPDATA unset) and when the file is absent.
    ...    Same dual-ini precedent as Seed Storage Path In
    ...    (files.loopback.robot).
    ${appdata}=    Get Environment Variable    APPDATA    default=${EMPTY}
    IF    $appdata == ''    RETURN
    ${ini}=    Set Variable    ${appdata}${/}LAN Messenger${/}LAN Messenger.ini
    ${exists}=    Run Keyword And Return Status    File Should Exist    ${ini}
    IF    not ${exists}    RETURN
    ${code}=    Set Variable    import configparser,sys; p=sys.argv[1]; c=configparser.ConfigParser(); c.optionxform=str; c.read(p); s='Appearance'; k='IconPack'; c.remove_option(s,k) if c.has_option(s,k) else 0; c.remove_section(s) if c.has_section(s) and not c.options(s) else 0; c.write(open(p,'w'))
    ${res}=    Run Process    python3    -c    ${code}    ${ini}
    Should Be Equal As Integers    ${res.rc}    0
Capture Pack Shots
    [Documentation]    Restart the app under ${pack}, open the self-chat,
    ...    pin both windows and capture Main + Chat + desktop. Ends with
    ...    the app closed so the next pack starts from a clean seed.
    [Arguments]    ${pack}
    Run Keyword And Ignore Error    Close LMC
    ${ini}=    Seed App Config    ${SELF_PEER}    ${pack}
    Launch LMC    ${ini}
    Open Self Chat
    Place Window    name=MainWindow    ${MAIN_X}    ${MAIN_Y}    ${MAIN_W}    ${MAIN_H}
    Place Window    name=ChatWindow    ${CHAT_X}    ${CHAT_Y}    ${CHAT_W}    ${CHAT_H}
    Sleep    2s
    Window Should Be Visible    MainWindow
    Window Should Be Visible    ChatWindow
    Dump Object Tree    output_file=${OUTPUT_DIR}${/}iconpack-${pack}-ui-tree.json
    Grab Screenshot    output_file=${OUTPUT_DIR}${/}iconpack-${pack}-main.png    locator=name=MainWindow visible=true    frame=${TRUE}
    Log    WINDOW SHOT: ${OUTPUT_DIR}${/}iconpack-${pack}-main.png
    Grab Screenshot    output_file=${OUTPUT_DIR}${/}iconpack-${pack}-chat.png    locator=name=ChatWindow visible=true    frame=${TRUE}
    Log    WINDOW SHOT: ${OUTPUT_DIR}${/}iconpack-${pack}-chat.png
    ${desktop}=    Capture Desktop Screenshot
    Log    DESKTOP SHOT (${pack}): ${desktop}
    Close LMC


*** Test Cases ***
Fluent Pack Shots
    [Documentation]    Default: SVG pack, Fluent icons (light/dark baked + shared root).
    Capture Pack Shots    fluent

Legacy Pack Shots
    [Documentation]    Baseline: PNG/ICO pack, needs no SVG plugin.
    Capture Pack Shots    legacy

Papirus Pack Shots
    [Documentation]    SVG pack, monochrome (light/dark baked per theme).
    Capture Pack Shots    papirus

Papirus Color Pack Shots
    [Documentation]    SVG pack, full-color upstream artwork.
    Capture Pack Shots    papirus-color

Wincolor Pack Shots
    [Documentation]    SVG pack, Windows system-color icons (light/dark).
    Capture Pack Shots    wincolor
