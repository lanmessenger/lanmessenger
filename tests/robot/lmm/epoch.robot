*** Settings ***
Documentation     Epoch migration and Depart hygiene between mock peers:
...               restart rejoin under the same name, re-announce stability,
...               and presence cleanup after Depart. Mock-only, no display
...               needed. The first-contact path is covered by every suite
...               setup; this file covers only the second-contact cases:
...               what happens when a known peer leaves and comes back.
Resource          ../mockstand.resource
Suite Setup       Start Epoch Stand
Suite Teardown    Stop Mock Stand


*** Variables ***
${LMM_PORT}       17776
${PEER_HOME}      ${TEMPDIR}${/}e2e-lmmd-epoch


*** Keywords ***
Start Epoch Stand
    [Documentation]    Daemon + two peers, cross-visible both directions,
    ...    event cursor reset for delivery.
    Start Mock Stand    ${LMM_PORT}    ${PEER_HOME}
    Add Peer    EpochAlice
    Add Peer    EpochBob
    Wait For Contact Ready    EpochAlice    EpochBob    timeout=30s
    Wait For Contact Ready    EpochBob    EpochAlice    timeout=30s
    Reset Event Cursor

Contacts Should Lack
    [Documentation]    Fail until ${observer} no longer lists ${userId}
    ...    (for Wait Until Keyword Succeeds polling after Depart).
    [Arguments]    ${observer}    ${userId}
    ${contacts}=    Peer Contacts    ${observer}
    ${ids}=    Evaluate    [c["userId"] for c in $contacts]
    Should Not Contain    ${ids}    ${userId}


*** Test Cases ***
Restart Rejoins After Remove And Re-Add
    [Documentation]    A peer removed (graceful Depart) and re-added under
    ...    the same name migrates at once: the new epoch (wall clock on a
    ...    wiped home) beats the survivor's high-water, the stale Depart
    ...    (equal epoch) is honored, and delivery resumes both ways with
    ...    no manual refresh.
    ${ev}=    Send Message And Wait    EpochAlice    EpochBob    e2e-epoch-001
    Should Be Equal    ${ev}[fromName]    EpochAlice
    Remove Peer    EpochBob
    Add Peer    EpochBob
    Wait For Contact Ready    EpochBob    EpochAlice    timeout=30s
    Wait For Contact Ready    EpochAlice    EpochBob    timeout=30s
    ${ev}=    Send Message And Wait    EpochBob    EpochAlice    e2e-epoch-002
    Should Be Equal    ${ev}[fromName]    EpochBob
    ${ev}=    Send Message And Wait    EpochAlice    EpochBob    e2e-epoch-003
    Should Be Equal    ${ev}[fromName]    EpochAlice

Re-Announce Keeps Ready Path
    [Documentation]    Back-to-back announces on live connections change
    ...    nothing: ready holds and delivery goes through. Idle-path smoke
    ...    only — the connecting-handshake race is timing-sensitive and is
    ...    deliberately not covered here.
    Repeat Keyword    3 times    Announce Peer    EpochAlice
    Repeat Keyword    3 times    Announce Peer    EpochBob
    Wait For Contact Ready    EpochAlice    EpochBob    timeout=30s
    Wait For Contact Ready    EpochBob    EpochAlice    timeout=30s
    ${ev}=    Send Message And Wait    EpochAlice    EpochBob    e2e-epoch-010
    Should Be Equal    ${ev}[fromName]    EpochAlice

Depart Removes Presence And Fast-Fails Sends
    [Documentation]    After Depart the survivor drops presence (contact
    ...    event plus contacts list) and sends to the stale userId fail
    ...    instead of pending silently. Runs last: the peer stays removed.
    ${c}=    Wait For Contact Ready    EpochAlice    EpochBob    timeout=30s
    ${bobId}=    Set Variable    ${c}[userId]
    Remove Peer    EpochBob
    Wait For Event    contact.removed    peer=EpochAlice
    ...    timeout=15s    userId=${bobId}
    Wait Until Keyword Succeeds    30s    2s
    ...    Contacts Should Lack    EpochAlice    ${bobId}
    Run Keyword And Expect Error    *unknown recipient*
    ...    Send Message    EpochAlice    ${bobId}    e2e-epoch-020
