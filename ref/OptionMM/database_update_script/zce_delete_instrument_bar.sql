update POSITIONPRORESET set instrumentid=replace(instrumentid,'-C-','C');
update POSITIONPRORESET set instrumentid=replace(instrumentid,'-P-','P');

update TRADES set instrumentid =replace(instrumentid,'-C-','C');
update TRADES set instrumentid =replace(instrumentid,'-P-','P');

update INSTRUMENT set instrumentid =replace(instrumentid,'-C-','C');
update INSTRUMENT set instrumentid =replace(instrumentid,'-P-','P');
update INSTRUMENT set instrumentname =replace(instrumentname,'-C-','C');
update INSTRUMENT set instrumentname =replace(instrumentname,'-P-','P');
update INSTRUMENT set childinstruments=replace(childinstruments,'-C-','C');
update INSTRUMENT set childinstruments=replace(childinstruments,'-P-','P');

update QUOTEREQUESTS set instrumentid =replace(instrumentid,'-C-','C');
update QUOTEREQUESTS set instrumentid =replace(instrumentid,'-P-','P');

update RISK set instrumentid =replace(instrumentid,'-C-','C');
update RISK set instrumentid =replace(instrumentid,'-P-','P');

update POSITIONPRERESET  set  instrumentid =replace(instrumentid,'-C-','C');
update POSITIONPRERESET  set  instrumentid =replace(instrumentid,'-P-','P');


