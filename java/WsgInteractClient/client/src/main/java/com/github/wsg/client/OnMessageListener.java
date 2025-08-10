package com.github.wsg.client;


import java.util.Map;


/**
 * 单线程回调处理，如果需要多线程环境执行，可自己创建处理线程池
 * */
public abstract class OnMessageListener {


    public void onOpen(String connId, Map<String,Object> source) {

    }

    public void onTextMessage(String message, Map<String,Object> source) {

    }


    public void onBinaryMessage(byte[] message, Map<String,Object> source) {

    }

    public void onClose(String connId, Map<String,Object> source) {

    }
}
