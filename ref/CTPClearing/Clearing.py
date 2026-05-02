# -*- coding: utf-8 -*-
import pandas as pd
import math
import time 
# https://blog.csdn.net/weixin_38215395/article/details/78679296?fps=1&locationNum=2
# https://blog.csdn.net/weixin_38215395/article/details/78679296?fps=1&locationNum=2

file="结算单_20180601.txt"
today=time.mktime(time.strptime("2018/06/01 15:00:00", "%Y/%m/%d %H:%M:%S"))   # time.time()

#读取数据函数,返回list类型的训练数据集和测试数据集
def loadData(file):   
    cdata=[]
    with open(file) as txtData:
        lines=txtData.readlines()
        for line in lines:
            lineData=line.strip()     #去除空白 
            if lineData!=""and lineData[1]!="-":                
                cdata.append(lineData.replace(" ",""))
    return  cdata

def splitData(line): 
    return line.split("|") 

def getdf():    
    con={ "cu1806": {"isMM": True,  "isMain":False,
                        "expireTime": "2018/05/25 15:00:00",
                        "strike": [47000,48000,49000,50000,51000,52000,53000,54000,55000,56000,57000]
                        },  #  1
          "cu1807": { "isMM": True, "isMain":True,
                        "expireTime": "2018/06/25 15:00:00",  #  
                        "strike": [47000,48000,49000,50000,51000,52000,53000,54000,55000,56000,57000]
                        },  #   2
          "cu1808": { "isMM": True, "isMain":False,
                        "expireTime": "2018/07/25 15:00:00",  #  
                        "strike":[47000,48000,49000,50000,51000,52000,53000,54000,55000,56000,57000]
                        },  #   3   
          "cu1809": { "isMM": True, "isMain":False,
                        "expireTime": "2018/08/27 15:00:00",  #  
                        "strike": [48000,49000,50000,51000,52000,53000,54000,55000,56000,57000,58000]
                        },  #   4
          "cu1810": { "isMM": False, "isMain":False,
                        "expireTime": "2018/09/21 15:00:00",  #  
                        "strike": [48000,49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000]
                        },  #  5
          "cu1811": { "isMM": False, "isMain":False,
                        "expireTime": "2018/10/25 15:00:00",  #  
                        "strike": [48000,49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000,60000,61000,62000,63000]
                        },  #   6    
          "cu1812": { "isMM": False, "isMain":False,
                        "expireTime": "2018/11/26 15:00:00",  #  
                        "strike": [48000,49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000]
                        },  #  7  
          "cu1901": { "isMM": False, "isMain":False,
                        "expireTime": "2018/12/25 15:00:00",  #  
                        "strike": [48000,49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000,60000]
                        },  #   8  
          "cu1902": { "isMM":False, "isMain":False,
                        "expireTime": "2019/01/24 15:00:00",  #  
                        "strike": [48000,49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000,60000]
                        },  #  9 
          "cu1903": { "isMM": False, "isMain":False,
                        "expireTime": "2019/02/22 15:00:00",  #  
                        "strike": [49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000,60000]
                        },  # 10
          "cu1904": { "isMM":False, "isMain":False,
                        "expireTime": "2019/03/25 15:00:00",  #  
                        "strike": [49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000,60000,61000,62000]
                        },  # 11  
          "cu1905": { "isMM": False, "isMain":False,
                        "expireTime": "2019/04/25 15:00:00",  #  
                        "strike": [46000,47000,48000,49000,50000,51000,52000,53000,54000,55000,56000,57000,58000,59000,60000,61000,62000,63000]
                        },  #  12      
         }
    
    df=pd.DataFrame(None,index=[0],columns=[
                        "flag","type","expire","code","strike", "multiplier","minMove","fwd", "vol" ,    
                        "netPos","yLongPos","yShortPos","tLongPos","tShortPos","delta","gamma","vega","theta",
                        ])  
    
    # 期货/期权数据字典  : 行情、持仓 以及基本信息       
    ii=0    
    for m in con: 
        # spot
        df.loc[ii,"flag"]=True
        df.loc[ii,"type"]="spot"
        df.loc[ii,"expire"]=-(time.time()-time.mktime(time.strptime(con[m]["expireTime"], "%Y/%m/%d %H:%M:%S")))/(24*3600*365)       
        df.loc[ii,"code"]=m 
        df.loc[ii,"strike"]=0
        df.loc[ii,"multiplier"]=5
        df.loc[ii,"minMove"]=10  
        df.loc[ii,"fwd"]=0  
        df.loc[ii,"vol"]=0  
        df.loc[ii,"netPos"]=0
        df.loc[ii,"yShortPos"]=0
        df.loc[ii,"yLongPos"] =0
        df.loc[ii,"tShortPos"]=0
        df.loc[ii,"tLongPos"] =0      
        df.loc[ii,"delta"]=0       
        df.loc[ii,"gamma"]=0
        df.loc[ii,"vega"]=0
        df.loc[ii,"theta"]=0
        ii +=1        
        for k in con[m]["strike"]:        
            # option  - call
            df.loc[ii,"flag"]=True
            df.loc[ii,"type"]="call"
            df.loc[ii,"expire"]=-(time.time()-time.mktime(time.strptime(con[m]["expireTime"], "%Y/%m/%d %H:%M:%S")))/(24*3600*365)  
            df.loc[ii,"code"]=m+"C"+str(k)
            df.loc[ii,"strike"]=k 
            df.loc[ii,"multiplier"]=5
            df.loc[ii,"minMove"]=1 
            df.loc[ii,"fwd"]=0  
            df.loc[ii,"vol"]=0  
            df.loc[ii,"netPos"]=0
            df.loc[ii,"yShortPos"]=0
            df.loc[ii,"yLongPos"] =0
            df.loc[ii,"tShortPos"]=0
            df.loc[ii,"tLongPos"] =0      
            df.loc[ii,"delta"]=0       
            df.loc[ii,"gamma"]=0
            df.loc[ii,"vega"]=0
            df.loc[ii,"theta"]=0       
            # option  - put
            ii +=1
            df.loc[ii,"flag"]=True
            df.loc[ii,"type"]="put"
            df.loc[ii,"expire"]=-(time.time()-time.mktime(time.strptime(con[m]["expireTime"], "%Y/%m/%d %H:%M:%S")))/(24*3600*365) 
            df.loc[ii,"code"]=m+"P"+str(k)
            df.loc[ii,"multiplier"]=5
            df.loc[ii,"minMove"]=1 
            df.loc[ii,"fwd"]=0  
            df.loc[ii,"vol"]=0  
            df.loc[ii,"netPos"]=0
            df.loc[ii,"strike"]=k     
            df.loc[ii,"yShortPos"]=0
            df.loc[ii,"yLongPos"] =0
            df.loc[ii,"tShortPos"]=0
            df.loc[ii,"tLongPos"] =0     
            df.loc[ii,"delta"]=0       
            df.loc[ii,"gamma"]=0
            df.loc[ii,"vega"]=0
            df.loc[ii,"theta"]=0
            ii +=1
    #~~
    df=df.set_index("code")
    return df
# ~~~~~~~~~~~~~~~~~~~~~
def checkTradingTime():
    t = time.localtime()
    if  t[3]<=8 or t[3]>=15:
        return False
    elif t[3]==10 and t[4]>=15 and t[4]<=30:
        return  False
    elif t[3]==11 and  t[4]>=30:
        return  False
    elif t[3]==12:
        return  False
    elif t[3]==13 and t[4]<=30:
        return False
    else:
        return  True    
def getRuleSpread(bid,isLatest):            
    spread=bid # 默认值 isLatest 是否 持续报价， 否则 响应询价    
    if bid<500: # 6% 
        spread=max(bid*0.12,20) if isLatest else max(bid*0.14,30)
    elif 500<=bid<1000:# 5%
        spread=max(bid*0.10,60) if isLatest else max(bid*0.12,70)
    elif 1000<=bid<3000: # 5.2% 
        spread=max(bid*0.08,100) if isLatest else max(bid*0.10,120)     
    else:
        spread=max(bid*0.06,240) if isLatest else max(bid*0.08,300)    
    return math.floor(spread)
 
def getNetPos(code):    
    return df.loc[code,"tLongPos"]+df.loc[code,"yLongPos"]-df.loc[code,"tShortPos"]-df.loc[code,"yShortPos"] 


def getEquity(a):
    em=0
    for k in a:
        if "市值权益" in k:
            n=k.find(")：")
            em=k[n+2:]            
            break
    return float(em)