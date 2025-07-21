package com.wsg.admin.manager;


import java.util.Map;
import java.util.concurrent.Executor;


/**
 * 单线程回调处理，如果需要多线程环境执行，可自己创建处理线程池
 * */
public abstract class MessageListener {



    public void onTextMessage(String message, Map<String,Object> source) {

    }


    public void onBinaryMessage(byte[] message, Map<String,Object> source) {

    }
}
