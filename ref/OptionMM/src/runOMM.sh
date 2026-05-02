#!/bin/bash 
# 
# application server management script. 
# version: 2.0
# creator: xyd
# date: 2019/11/29

workdir=$(cd $(dirname $0); pwd)
PRONAME=$2
LOGNAME=run.log
pid=''

getPid()
{
	pid=`ps -a | awk '($4~/'$PRONAME'/){print $1}'`
}

#
# is_running <proc_name> 
# returns 0 if process <proc_name> is running.
#
is_running()
{
	getPid
	if [ "$pid" = "" ]
	then
		return 1	# not running
	else
		return 0	# is running
	fi
}
 
#
# not_running <proc_name> 
# returns 0 if process <proc_name> is not running.
#
not_running()
{
	getPid
	if [ "$pid" = "" ]
	then
		return 0	# not running
	else
		return 1	# is running
  fi
}

#
# killpro <proc_name> 
# kill it with -9.
#
killpro()
{
 getPid
 if [ "${pid}" != "" ]
 then
   kill -9 $pid
   res=$?
   killtime=`date`
   echo >> $LOGNAME
   echo $PRONAME is killed at ${killtime}: $res >> $LOGNAME
 fi
}

case "$1" in

'start')
if not_running
then
   echo "$PRONAME will be started"
   starttime=`date`
   echo >> $LOGNAME
   echo $PRONAME is started at $starttime >> $LOGNAME
   echo >> $LOGNAME
   nohup $workdir/$PRONAME &>>$LOGNAME &
   echo "$PRONAME started"
else
   echo "$PRONAME is already running, please stop first"
fi
	;;

'stop')
if is_running 
then
   echo "$PRONAME will be stopped"
   killpro 
   echo "$PRONAME stopped"
else
   echo "$PRONAME is already stopped"
fi
;;

'status')
if is_running
then
  echo "$PRONAME is running"
else
  echo "$PRONAME is not running"
fi
;;

'-pid')
   getPid
   echo "$PRONAME pid is $pid" 
;;

'-test')
	getPid
	echo "$pid"
	echo "$workdir"
;;

*)
	echo  "Need parameter: $0 { start | stop | status | -pid | -test }"
	;;
esac
