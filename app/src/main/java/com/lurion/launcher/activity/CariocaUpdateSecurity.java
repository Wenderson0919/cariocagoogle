package com.nexion.launcher.activity;
import android.content.Context;
import android.content.pm.*;
import android.os.Build;
import com.nexion.launcher.update.UpdateInfo;
import java.io.*;
import java.security.MessageDigest;
import java.util.*;
final class CariocaUpdateSecurity {
    static void verify(Context c,File apk,UpdateInfo info)throws Exception{
        if(info==null||info.getSha256()==null)throw new IOException("Manifesto ausente");
        MessageDigest digest=MessageDigest.getInstance("SHA-256");
        try(InputStream in=new FileInputStream(apk)){byte[] b=new byte[65536];int n;while((n=in.read(b))!=-1)digest.update(b,0,n);}
        StringBuilder hash=new StringBuilder();for(byte b:digest.digest())hash.append(String.format(Locale.ROOT,"%02x",b&255));
        if(!hash.toString().equalsIgnoreCase(info.getSha256()))throw new IOException("SHA-256 inválido");
        PackageManager pm=c.getPackageManager();int flags=Build.VERSION.SDK_INT>=28?PackageManager.GET_SIGNING_CERTIFICATES:PackageManager.GET_SIGNATURES;
        PackageInfo current=pm.getPackageInfo(c.getPackageName(),flags), next=pm.getPackageArchiveInfo(apk.getAbsolutePath(),flags);
        if(next==null||!c.getPackageName().equals(next.packageName))throw new IOException("Pacote incorreto");
        long oldVersion=Build.VERSION.SDK_INT>=28?current.getLongVersionCode():current.versionCode;
        long newVersion=Build.VERSION.SDK_INT>=28?next.getLongVersionCode():next.versionCode;
        if(newVersion<=oldVersion||newVersion!=info.getVersionCode())throw new IOException("Versão incorreta");
        Signature[] a=Build.VERSION.SDK_INT>=28?(current.signingInfo==null?null:current.signingInfo.getApkContentsSigners()):current.signatures;
        Signature[] b=Build.VERSION.SDK_INT>=28?(next.signingInfo==null?null:next.signingInfo.getApkContentsSigners()):next.signatures;
        if(a==null||b==null||a.length==0||!new HashSet<>(Arrays.asList(a)).equals(new HashSet<>(Arrays.asList(b))))throw new IOException("Assinatura diferente");
    }
}