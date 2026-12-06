(function dartProgram(){function copyProperties(a,b){var s=Object.keys(a)
for(var r=0;r<s.length;r++){var q=s[r]
b[q]=a[q]}}function mixinPropertiesHard(a,b){var s=Object.keys(a)
for(var r=0;r<s.length;r++){var q=s[r]
if(!b.hasOwnProperty(q)){b[q]=a[q]}}}function mixinPropertiesEasy(a,b){Object.assign(b,a)}var z=function(){var s=function(){}
s.prototype={p:{}}
var r=new s()
if(!(Object.getPrototypeOf(r)&&Object.getPrototypeOf(r).p===s.prototype.p))return false
try{if(typeof navigator!="undefined"&&typeof navigator.userAgent=="string"&&navigator.userAgent.indexOf("Chrome/")>=0)return true
if(typeof version=="function"&&version.length==0){var q=version()
if(/^\d+\.\d+\.\d+\.\d+$/.test(q))return true}}catch(p){}return false}()
function inherit(a,b){a.prototype.constructor=a
a.prototype["$i"+a.name]=a
if(b!=null){if(z){Object.setPrototypeOf(a.prototype,b.prototype)
return}var s=Object.create(b.prototype)
copyProperties(a.prototype,s)
a.prototype=s}}function inheritMany(a,b){for(var s=0;s<b.length;s++){inherit(b[s],a)}}function mixinEasy(a,b){mixinPropertiesEasy(b.prototype,a.prototype)
a.prototype.constructor=a}function mixinHard(a,b){mixinPropertiesHard(b.prototype,a.prototype)
a.prototype.constructor=a}function lazy(a,b,c,d){var s=a
a[b]=s
a[c]=function(){if(a[b]===s){a[b]=d()}a[c]=function(){return this[b]}
return a[b]}}function lazyFinal(a,b,c,d){var s=a
a[b]=s
a[c]=function(){if(a[b]===s){var r=d()
if(a[b]!==s){A.h4(b)}a[b]=r}var q=a[b]
a[c]=function(){return q}
return q}}function makeConstList(a,b){if(b!=null)A.a8(a,b)
a.$flags=7
return a}function convertToFastObject(a){function t(){}t.prototype=a
new t()
return a}function convertAllToFastObject(a){for(var s=0;s<a.length;++s){convertToFastObject(a[s])}}var y=0
function instanceTearOffGetter(a,b){var s=null
return a?function(c){if(s===null)s=A.cO(b)
return new s(c,this)}:function(){if(s===null)s=A.cO(b)
return new s(this,null)}}function staticTearOffGetter(a){var s=null
return function(){if(s===null)s=A.cO(a).prototype
return s}}var x=0
function tearOffParameters(a,b,c,d,e,f,g,h,i,j){if(typeof h=="number"){h+=x}return{co:a,iS:b,iI:c,rC:d,dV:e,cs:f,fs:g,fT:h,aI:i||0,nDA:j}}function installStaticTearOff(a,b,c,d,e,f,g,h){var s=tearOffParameters(a,true,false,c,d,e,f,g,h,false)
var r=staticTearOffGetter(s)
a[b]=r}function installInstanceTearOff(a,b,c,d,e,f,g,h,i,j){c=!!c
var s=tearOffParameters(a,false,c,d,e,f,g,h,i,!!j)
var r=instanceTearOffGetter(c,s)
a[b]=r}function setOrUpdateInterceptorsByTag(a){var s=v.interceptorsByTag
if(!s){v.interceptorsByTag=a
return}copyProperties(a,s)}function setOrUpdateLeafTags(a){var s=v.leafTags
if(!s){v.leafTags=a
return}copyProperties(a,s)}function updateTypes(a){var s=v.types
var r=s.length
s.push.apply(s,a)
return r}function updateHolder(a,b){copyProperties(b,a)
return a}var hunkHelpers=function(){var s=function(a,b,c,d,e){return function(f,g,h,i){return installInstanceTearOff(f,g,a,b,c,d,[h],i,e,false)}},r=function(a,b,c,d){return function(e,f,g,h){return installStaticTearOff(e,f,a,b,c,[g],h,d)}}
return{inherit:inherit,inheritMany:inheritMany,mixin:mixinEasy,mixinHard:mixinHard,installStaticTearOff:installStaticTearOff,installInstanceTearOff:installInstanceTearOff,_instance_0u:s(0,0,null,["$0"],0),_instance_1u:s(0,1,null,["$1"],0),_instance_2u:s(0,2,null,["$2"],0),_instance_0i:s(1,0,null,["$0"],0),_instance_1i:s(1,1,null,["$1"],0),_instance_2i:s(1,2,null,["$2"],0),_static_0:r(0,null,["$0"],0),_static_1:r(1,null,["$1"],0),_static_2:r(2,null,["$2"],0),makeConstList:makeConstList,lazy:lazy,lazyFinal:lazyFinal,updateHolder:updateHolder,convertToFastObject:convertToFastObject,updateTypes:updateTypes,setOrUpdateInterceptorsByTag:setOrUpdateInterceptorsByTag,setOrUpdateLeafTags:setOrUpdateLeafTags}}()
function initializeDeferredHunk(a){x=v.types.length
a(hunkHelpers,v,w,$)}var J={
cU(a,b,c,d){return{i:a,p:b,e:c,x:d}},
cR(a){var s,r,q,p,o,n="_$dart_js",m=a[v.dispatchPropertyName]
if(m==null)if($.cS==null){A.fT()
m=a[v.dispatchPropertyName]}if(m!=null){s=m.p
if(!1===s)return m.i
if(!0===s)return a
r=Object.getPrototypeOf(a)
if(s===r)return m.i
if(m.e===r)throw A.h(A.dc("Return interceptor for "+A.l(s(a,m))))}q=a.constructor
if(q==null)p=null
else{o=$.c7
if(o==null)o=$.c7=A.cn(n)
p=q[o]}if(p!=null)return p
p=A.fY(a)
if(p!=null)return p
if(typeof a=="function")return B.q
s=Object.getPrototypeOf(a)
if(s==null)return B.h
if(s===Object.prototype)return B.h
if(typeof q=="function"){o=$.c7
if(o==null)o=$.c7=A.cn(n)
Object.defineProperty(q,o,{value:B.c,enumerable:false,writable:true,configurable:true})
return B.c}return B.c},
W(a){if(typeof a=="number"){if(Math.floor(a)==a)return J.ai.prototype
return J.aW.prototype}if(typeof a=="string")return J.ak.prototype
if(a==null)return J.aj.prototype
if(typeof a=="boolean")return J.aV.prototype
if(Array.isArray(a))return J.v.prototype
if(typeof a!="object"){if(typeof a=="function")return J.A.prototype
if(typeof a=="symbol")return J.a1.prototype
if(typeof a=="bigint")return J.a0.prototype
return a}if(a instanceof A.c)return a
return J.cR(a)},
dH(a){if(typeof a=="string")return J.ak.prototype
if(a==null)return a
if(Array.isArray(a))return J.v.prototype
if(typeof a!="object"){if(typeof a=="function")return J.A.prototype
if(typeof a=="symbol")return J.a1.prototype
if(typeof a=="bigint")return J.a0.prototype
return a}if(a instanceof A.c)return a
return J.cR(a)},
cQ(a){if(a==null)return a
if(Array.isArray(a))return J.v.prototype
if(typeof a!="object"){if(typeof a=="function")return J.A.prototype
if(typeof a=="symbol")return J.a1.prototype
if(typeof a=="bigint")return J.a0.prototype
return a}if(a instanceof A.c)return a
return J.cR(a)},
cX(a,b){if(a==null)return b==null
if(typeof a!="object")return b!=null&&a===b
return J.W(a).A(a,b)},
e0(a,b){return J.cQ(a).H(a,b)},
br(a){return J.W(a).gn(a)},
cY(a){return J.cQ(a).gp(a)},
cA(a){return J.dH(a).gj(a)},
e1(a){return J.W(a).gk(a)},
e2(a,b,c){return J.cQ(a).J(a,b,c)},
aN(a){return J.W(a).h(a)},
e:function e(){},
aV:function aV(){},
aj:function aj(){},
o:function o(){},
L:function L(){},
ba:function ba(){},
aw:function aw(){},
A:function A(){},
a0:function a0(){},
a1:function a1(){},
v:function v(a){this.$ti=a},
aU:function aU(){},
bE:function bE(a){this.$ti=a},
aP:function aP(a,b,c){var _=this
_.a=a
_.b=b
_.c=0
_.d=null
_.$ti=c},
aX:function aX(){},
ai:function ai(){},
aW:function aW(){},
ak:function ak(){}},A={cD:function cD(){},
cN(a,b,c){return a},
cT(a){var s,r
for(s=$.z.length,r=0;r<s;++r)if(a===$.z[r])return!0
return!1},
eh(a,b,c,d){if(t.V.b(a))return new A.af(a,b,c.i("@<0>").t(d).i("af<1,2>"))
return new A.R(a,b,c.i("@<0>").t(d).i("R<1,2>"))},
aZ:function aZ(a){this.a=a},
d:function d(){},
M:function M(){},
a2:function a2(a,b,c){var _=this
_.a=a
_.b=b
_.c=0
_.d=null
_.$ti=c},
R:function R(a,b,c){this.a=a
this.b=b
this.$ti=c},
af:function af(a,b,c){this.a=a
this.b=b
this.$ti=c},
b0:function b0(a,b,c){var _=this
_.a=null
_.b=a
_.c=b
_.$ti=c},
I:function I(a,b,c){this.a=a
this.b=b
this.$ti=c},
ah:function ah(){},
dN(a){var s=A.dM(a)
if(s!=null)return s
return"minified:"+a},
hr(a,b){var s
if(b!=null){s=b.x
if(s!=null)return s}return t.p.b(a)},
l(a){var s
if(typeof a=="string")return a
if(typeof a=="number"){if(a!==0)return""+a}else if(!0===a)return"true"
else if(!1===a)return"false"
else if(a==null)return"null"
s=J.aN(a)
return s},
bb(a){var s,r=$.d7
if(r==null)r=$.d7=Symbol("identityHashCode")
s=a[r]
if(s==null){s=Math.random()*0x3fffffff|0
a[r]=s}return s},
bc(a){var s,r,q,p
if(a instanceof A.c)return A.y(A.ab(a),null)
s=J.W(a)
if(s===B.o||s===B.r||t.o.b(a)){r=B.d(a)
if(r!=="Object"&&r!=="")return r
q=a.constructor
if(typeof q=="function"){p=q.name
if(typeof p=="string"&&p!=="Object"&&p!=="")return p}}return A.y(A.ab(a),null)},
ej(a){var s,r,q
if(typeof a=="number"||A.ch(a))return J.aN(a)
if(typeof a=="string")return JSON.stringify(a)
if(a instanceof A.P)return a.h(0)
s=$.e_()
for(r=0;r<1;++r){q=s[r].aH(a)
if(q!=null)return q}return"Instance of '"+A.bc(a)+"'"},
ei(a){var s=a.$thrownJsError
if(s==null)return null
return A.X(s)},
d8(a,b){var s
if(a.$thrownJsError==null){s=new Error()
A.u(a,s)
a.$thrownJsError=s
s.stack=b.h(0)}},
E(a,b){if(a==null)J.cA(a)
throw A.h(A.fO(a,b))},
fO(a,b){var s,r="index"
if(!A.dx(b))return new A.H(!0,b,r,null)
s=J.cA(a)
if(b<0||b>=s)return A.ed(b,s,a,r)
return new A.as(null,null,!0,b,r,"Value not in range")},
h(a){return A.u(a,new Error())},
u(a,b){var s
if(a==null)a=new A.J()
b.dartException=a
s=A.h6
if("defineProperty" in Object){Object.defineProperty(b,"message",{get:s})
b.name=""}else b.toString=s
return b},
h6(){return J.aN(this.dartException)},
cy(a,b){throw A.u(a,b==null?new Error():b)},
h5(a,b,c){var s
if(b==null)b=0
if(c==null)c=0
s=Error()
A.cy(A.f5(a,b,c),s)},
f5(a,b,c){var s,r,q,p,o,n,m,l,k
if(typeof b=="string")s=b
else{r="[]=;add;removeWhere;retainWhere;removeRange;setRange;setInt8;setInt16;setInt32;setUint8;setUint16;setUint32;setFloat32;setFloat64".split(";")
q=r.length
p=b
if(p>q){c=p/q|0
p%=q}s=r[p]}o=typeof c=="string"?c:"modify;remove from;add to".split(";")[c]
n=t.j.b(a)?"list":"ByteData"
m=a.$flags|0
l="a "
if((m&4)!==0)k="constant "
else if((m&2)!==0){k="unmodifiable "
l="an "}else k=(m&1)!==0?"fixed-length ":""
return new A.ax("'"+s+"': Cannot "+o+" "+l+k+n)},
h3(a){throw A.h(A.Z(a))},
K(a){var s,r,q,p,o,n
a=A.h2(a.replace(String({}),"$receiver$"))
s=a.match(/\\\$[a-zA-Z]+\\\$/g)
if(s==null)s=A.a8([],t.s)
r=s.indexOf("\\$arguments\\$")
q=s.indexOf("\\$argumentsExpr\\$")
p=s.indexOf("\\$expr\\$")
o=s.indexOf("\\$method\\$")
n=s.indexOf("\\$receiver\\$")
return new A.bL(a.replace(new RegExp("\\\\\\$arguments\\\\\\$","g"),"((?:x|[^x])*)").replace(new RegExp("\\\\\\$argumentsExpr\\\\\\$","g"),"((?:x|[^x])*)").replace(new RegExp("\\\\\\$expr\\\\\\$","g"),"((?:x|[^x])*)").replace(new RegExp("\\\\\\$method\\\\\\$","g"),"((?:x|[^x])*)").replace(new RegExp("\\\\\\$receiver\\\\\\$","g"),"((?:x|[^x])*)"),r,q,p,o,n)},
bM(a){return function($expr$){var $argumentsExpr$="$arguments$"
try{$expr$.$method$($argumentsExpr$)}catch(s){return s.message}}(a)},
db(a){return function($expr$){try{$expr$.$method$}catch(s){return s.message}}(a)},
cE(a,b){var s=b==null,r=s?null:b.method
return new A.aY(a,r,s?null:b.receiver)},
ad(a){if(a==null)return new A.bI(a)
if(a instanceof A.ag)return A.O(a,a.a)
if(typeof a!=="object")return a
if("dartException" in a)return A.O(a,a.dartException)
return A.fG(a)},
O(a,b){if(t.C.b(b))if(b.$thrownJsError==null)b.$thrownJsError=a
return b},
fG(a){var s,r,q,p,o,n,m,l,k,j,i,h,g
if(!("message" in a))return a
s=a.message
if("number" in a&&typeof a.number=="number"){r=a.number
q=r&65535
if((B.p.az(r,16)&8191)===10)switch(q){case 438:return A.O(a,A.cE(A.l(s)+" (Error "+q+")",null))
case 445:case 5007:A.l(s)
return A.O(a,new A.ar())}}if(a instanceof TypeError){p=$.dP()
o=$.dQ()
n=$.dR()
m=$.dS()
l=$.dV()
k=$.dW()
j=$.dU()
$.dT()
i=$.dY()
h=$.dX()
g=p.q(s)
if(g!=null)return A.O(a,A.cE(s,g))
else{g=o.q(s)
if(g!=null){g.method="call"
return A.O(a,A.cE(s,g))}else if(n.q(s)!=null||m.q(s)!=null||l.q(s)!=null||k.q(s)!=null||j.q(s)!=null||m.q(s)!=null||i.q(s)!=null||h.q(s)!=null)return A.O(a,new A.ar())}return A.O(a,new A.bg(typeof s=="string"?s:""))}if(a instanceof RangeError){if(typeof s=="string"&&s.indexOf("call stack")!==-1)return new A.au()
s=function(b){try{return String(b)}catch(f){}return null}(a)
return A.O(a,new A.H(!1,null,null,typeof s=="string"?s.replace(/^RangeError:\s*/,""):s))}if(typeof InternalError=="function"&&a instanceof InternalError)if(typeof s=="string"&&s==="too much recursion")return new A.au()
return a},
X(a){var s
if(a instanceof A.ag)return a.b
if(a==null)return new A.aF(a)
s=a.$cachedTrace
if(s!=null)return s
s=new A.aF(a)
if(typeof a==="object")a.$cachedTrace=s
return s},
cV(a){if(a==null)return J.br(a)
if(typeof a=="object")return A.bb(a)
return J.br(a)},
fP(a,b){var s,r,q,p,o,n,m,l,k,j,i,h=a.length
for(s=0;s<h;){r=s+1
q=a[s]
s=r+1
p=a[r]
if(typeof q=="string"){o=b.b
if(o==null){n=Object.create(null)
n["<non-identifier-key>"]=n
delete n["<non-identifier-key>"]
b.b=n
o=n}m=o[q]
if(m==null)o[q]=b.D(q,p)
else m.b=p}else if(typeof q=="number"&&(q&0x3fffffff)===q){l=b.c
if(l==null){n=Object.create(null)
n["<non-identifier-key>"]=n
delete n["<non-identifier-key>"]
b.c=n
l=n}m=l[q]
if(m==null)l[q]=b.D(q,p)
else m.b=p}else{k=b.d
if(k==null){n=Object.create(null)
n["<non-identifier-key>"]=n
delete n["<non-identifier-key>"]
b.d=n
k=n}j=J.br(q)&1073741823
i=k[j]
if(i==null)k[j]=[b.D(q,p)]
else{r=b.ab(i,q)
if(r>=0)i[r].b=p
else i.push(b.D(q,p))}}}return b},
ff(a,b,c,d,e,f){switch(b){case 0:return a.$0()
case 1:return a.$1(c)
case 2:return a.$2(c,d)
case 3:return a.$3(c,d,e)
case 4:return a.$4(c,d,e,f)}throw A.h(A.d4("Unsupported number of arguments for wrapped closure"))},
aM(a,b){var s=a.$identity
if(!!s)return s
s=A.fM(a,b)
a.$identity=s
return s},
fM(a,b){var s
switch(b){case 0:s=a.$0
break
case 1:s=a.$1
break
case 2:s=a.$2
break
case 3:s=a.$3
break
case 4:s=a.$4
break
default:s=null}if(s!=null)return s.bind(a)
return function(c,d,e){return function(f,g,h,i){return e(c,d,f,g,h,i)}}(a,b,A.ff)},
e9(a2){var s,r,q,p,o,n,m,l,k,j,i=a2.co,h=a2.iS,g=a2.iI,f=a2.nDA,e=a2.aI,d=a2.fs,c=a2.cs,b=d[0],a=c[0],a0=i[b],a1=a2.fT
a1.toString
s=h?Object.create(new A.bJ().constructor.prototype):Object.create(new A.ae(null,null).constructor.prototype)
s.$initialize=s.constructor
r=h?function static_tear_off(){this.$initialize()}:function tear_off(a3,a4){this.$initialize(a3,a4)}
s.constructor=r
r.prototype=s
s.$_name=b
s.$_target=a0
q=!h
if(q)p=A.d3(b,a0,g,f)
else{s.$static_name=b
p=a0}s.$S=A.e5(a1,h,g)
s[a]=p
for(o=p,n=1;n<d.length;++n){m=d[n]
if(typeof m=="string"){l=i[m]
k=m
m=l}else k=""
j=c[n]
if(j!=null){if(q)m=A.d3(k,m,g,f)
s[j]=m}if(n===e)o=m}s.$C=o
s.$R=a2.rC
s.$D=a2.dV
return r},
e5(a,b,c){if(typeof a=="number")return a
if(typeof a=="string"){if(b)throw A.h("Cannot compute signature for static tearoff.")
return function(d,e){return function(){return e(this,d)}}(a,A.e3)}throw A.h("Error in functionType of tearoff")},
e6(a,b,c,d){var s=A.d2
switch(b?-1:a){case 0:return function(e,f){return function(){return f(this)[e]()}}(c,s)
case 1:return function(e,f){return function(g){return f(this)[e](g)}}(c,s)
case 2:return function(e,f){return function(g,h){return f(this)[e](g,h)}}(c,s)
case 3:return function(e,f){return function(g,h,i){return f(this)[e](g,h,i)}}(c,s)
case 4:return function(e,f){return function(g,h,i,j){return f(this)[e](g,h,i,j)}}(c,s)
case 5:return function(e,f){return function(g,h,i,j,k){return f(this)[e](g,h,i,j,k)}}(c,s)
default:return function(e,f){return function(){return e.apply(f(this),arguments)}}(d,s)}},
d3(a,b,c,d){if(c)return A.e8(a,b,d)
return A.e6(b.length,d,a,b)},
e7(a,b,c,d){var s=A.d2,r=A.e4
switch(b?-1:a){case 0:throw A.h(new A.bd("Intercepted function with no arguments."))
case 1:return function(e,f,g){return function(){return f(this)[e](g(this))}}(c,r,s)
case 2:return function(e,f,g){return function(h){return f(this)[e](g(this),h)}}(c,r,s)
case 3:return function(e,f,g){return function(h,i){return f(this)[e](g(this),h,i)}}(c,r,s)
case 4:return function(e,f,g){return function(h,i,j){return f(this)[e](g(this),h,i,j)}}(c,r,s)
case 5:return function(e,f,g){return function(h,i,j,k){return f(this)[e](g(this),h,i,j,k)}}(c,r,s)
case 6:return function(e,f,g){return function(h,i,j,k,l){return f(this)[e](g(this),h,i,j,k,l)}}(c,r,s)
default:return function(e,f,g){return function(){var q=[g(this)]
Array.prototype.push.apply(q,arguments)
return e.apply(f(this),q)}}(d,r,s)}},
e8(a,b,c){var s,r
if($.d0==null)$.d0=A.d_("interceptor")
if($.d1==null)$.d1=A.d_("receiver")
s=b.length
r=A.e7(s,c,a,b)
return r},
cO(a){return A.e9(a)},
e3(a,b){return A.cc(v.typeUniverse,A.ab(a.a),b)},
d2(a){return a.a},
e4(a){return a.b},
d_(a){var s,r,q,p=new A.ae("receiver","interceptor"),o=Object.getOwnPropertyNames(p)
o.$flags=1
s=o
for(o=s.length,r=0;r<o;++r){q=s[r]
if(p[q]===a)return q}throw A.h(A.aO("Field name "+a+" not found.",null))},
cn(a){return v.getIsolateTag(a)},
fY(a){var s,r,q,p,o,n=$.dI.$1(a),m=$.cm[n]
if(m!=null){Object.defineProperty(a,v.dispatchPropertyName,{value:m,enumerable:false,writable:true,configurable:true})
return m.i}s=$.cs[n]
if(s!=null)return s
r=v.interceptorsByTag[n]
if(r==null){q=$.dD.$2(a,n)
if(q!=null){m=$.cm[q]
if(m!=null){Object.defineProperty(a,v.dispatchPropertyName,{value:m,enumerable:false,writable:true,configurable:true})
return m.i}s=$.cs[q]
if(s!=null)return s
r=v.interceptorsByTag[q]
n=q}}if(r==null)return null
s=r.prototype
p=n[0]
if(p==="!"){m=A.cu(s)
$.cm[n]=m
Object.defineProperty(a,v.dispatchPropertyName,{value:m,enumerable:false,writable:true,configurable:true})
return m.i}if(p==="~"){$.cs[n]=s
return s}if(p==="-"){o=A.cu(s)
Object.defineProperty(Object.getPrototypeOf(a),v.dispatchPropertyName,{value:o,enumerable:false,writable:true,configurable:true})
return o.i}if(p==="+")return A.dK(a,s)
if(p==="*")throw A.h(A.dc(n))
if(v.leafTags[n]===true){o=A.cu(s)
Object.defineProperty(Object.getPrototypeOf(a),v.dispatchPropertyName,{value:o,enumerable:false,writable:true,configurable:true})
return o.i}else return A.dK(a,s)},
dK(a,b){var s=Object.getPrototypeOf(a)
Object.defineProperty(s,v.dispatchPropertyName,{value:J.cU(b,s,null,null),enumerable:false,writable:true,configurable:true})
return b},
cu(a){return J.cU(a,!1,null,!!a.$ix)},
h_(a,b,c){var s=b.prototype
if(v.leafTags[a]===true)return A.cu(s)
else return J.cU(s,c,null,null)},
fT(){if(!0===$.cS)return
$.cS=!0
A.fU()},
fU(){var s,r,q,p,o,n,m,l
$.cm=Object.create(null)
$.cs=Object.create(null)
A.fS()
s=v.interceptorsByTag
r=Object.getOwnPropertyNames(s)
if(typeof window!="undefined"){window
q=function(){}
for(p=0;p<r.length;++p){o=r[p]
n=$.dL.$1(o)
if(n!=null){m=A.h_(o,s[o],n)
if(m!=null){Object.defineProperty(n,v.dispatchPropertyName,{value:m,enumerable:false,writable:true,configurable:true})
q.prototype=n}}}}for(p=0;p<r.length;++p){o=r[p]
if(/^[A-Za-z_]/.test(o)){l=s[o]
s["!"+o]=l
s["~"+o]=l
s["-"+o]=l
s["+"+o]=l
s["*"+o]=l}}},
fS(){var s,r,q,p,o,n,m=B.i()
m=A.aa(B.j,A.aa(B.k,A.aa(B.e,A.aa(B.e,A.aa(B.l,A.aa(B.m,A.aa(B.n(B.d),m)))))))
if(typeof dartNativeDispatchHooksTransformer!="undefined"){s=dartNativeDispatchHooksTransformer
if(typeof s=="function")s=[s]
if(Array.isArray(s))for(r=0;r<s.length;++r){q=s[r]
if(typeof q=="function")m=q(m)||m}}p=m.getTag
o=m.getUnknownTag
n=m.prototypeForTag
$.dI=new A.co(p)
$.dD=new A.cp(o)
$.dL=new A.cq(n)},
aa(a,b){return a(b)||b},
fN(a,b){var s=b.length,r=v.rttc[""+s+";"+a]
if(r==null)return null
if(s===0)return r
if(s===r.length)return r.apply(null,b)
return r(b)},
h2(a){if(/[[\]{}()*+?.\\^$|]/.test(a))return a.replace(/[[\]{}()*+?.\\^$|]/g,"\\$&")
return a},
at:function at(){},
bL:function bL(a,b,c,d,e,f){var _=this
_.a=a
_.b=b
_.c=c
_.d=d
_.e=e
_.f=f},
ar:function ar(){},
aY:function aY(a,b,c){this.a=a
this.b=b
this.c=c},
bg:function bg(a){this.a=a},
bI:function bI(a){this.a=a},
ag:function ag(a,b){this.a=a
this.b=b},
aF:function aF(a){this.a=a
this.b=null},
P:function P(){},
bt:function bt(){},
bu:function bu(){},
bK:function bK(){},
bJ:function bJ(){},
ae:function ae(a,b){this.a=a
this.b=b},
bd:function bd(a){this.a=a},
al:function al(a){var _=this
_.a=0
_.f=_.e=_.d=_.c=_.b=null
_.r=0
_.$ti=a},
bF:function bF(a,b){this.a=a
this.b=b
this.c=null},
am:function am(a,b){this.a=a
this.$ti=b},
b_:function b_(a,b,c){var _=this
_.a=a
_.b=b
_.c=c
_.d=null},
co:function co(a){this.a=a},
cp:function cp(a){this.a=a},
cq:function cq(a){this.a=a},
a3:function a3(){},
ap:function ap(){},
b1:function b1(){},
a4:function a4(){},
an:function an(){},
ao:function ao(){},
b2:function b2(){},
b3:function b3(){},
b4:function b4(){},
b5:function b5(){},
b6:function b6(){},
b7:function b7(){},
b8:function b8(){},
aq:function aq(){},
b9:function b9(){},
aB:function aB(){},
aC:function aC(){},
aD:function aD(){},
aE:function aE(){},
cF(a,b){var s=b.c
return s==null?b.c=A.aI(a,"a_",[b.x]):s},
d9(a){var s=a.w
if(s===6||s===7)return A.d9(a.x)
return s===11||s===12},
el(a){return a.as},
cP(a){return A.cb(v.typeUniverse,a,!1)},
U(a1,a2,a3,a4){var s,r,q,p,o,n,m,l,k,j,i,h,g,f,e,d,c,b,a,a0=a2.w
switch(a0){case 5:case 1:case 2:case 3:case 4:return a2
case 6:s=a2.x
r=A.U(a1,s,a3,a4)
if(r===s)return a2
return A.dl(a1,r,!0)
case 7:s=a2.x
r=A.U(a1,s,a3,a4)
if(r===s)return a2
return A.dk(a1,r,!0)
case 8:q=a2.y
p=A.a9(a1,q,a3,a4)
if(p===q)return a2
return A.aI(a1,a2.x,p)
case 9:o=a2.x
n=A.U(a1,o,a3,a4)
m=a2.y
l=A.a9(a1,m,a3,a4)
if(n===o&&l===m)return a2
return A.cI(a1,n,l)
case 10:k=a2.x
j=a2.y
i=A.a9(a1,j,a3,a4)
if(i===j)return a2
return A.dm(a1,k,i)
case 11:h=a2.x
g=A.U(a1,h,a3,a4)
f=a2.y
e=A.fD(a1,f,a3,a4)
if(g===h&&e===f)return a2
return A.dj(a1,g,e)
case 12:d=a2.y
a4+=d.length
c=A.a9(a1,d,a3,a4)
o=a2.x
n=A.U(a1,o,a3,a4)
if(c===d&&n===o)return a2
return A.cJ(a1,n,c,!0)
case 13:b=a2.x
if(b<a4)return a2
a=a3[b-a4]
if(a==null)return a2
return a
default:throw A.h(A.aR("Attempted to substitute unexpected RTI kind "+a0))}},
a9(a,b,c,d){var s,r,q,p,o=b.length,n=A.cd(o)
for(s=!1,r=0;r<o;++r){q=b[r]
p=A.U(a,q,c,d)
if(p!==q)s=!0
n[r]=p}return s?n:b},
fE(a,b,c,d){var s,r,q,p,o,n,m=b.length,l=A.cd(m)
for(s=!1,r=0;r<m;r+=3){q=b[r]
p=b[r+1]
o=b[r+2]
n=A.U(a,o,c,d)
if(n!==o)s=!0
l.splice(r,3,q,p,n)}return s?l:b},
fD(a,b,c,d){var s,r=b.a,q=A.a9(a,r,c,d),p=b.b,o=A.a9(a,p,c,d),n=b.c,m=A.fE(a,n,c,d)
if(q===r&&o===p&&m===n)return b
s=new A.bl()
s.a=q
s.b=o
s.c=m
return s},
a8(a,b){a[v.arrayRti]=b
return a},
dG(a){var s=a.$S
if(s!=null){if(typeof s=="number")return A.fR(s)
return a.$S()}return null},
fV(a,b){var s
if(A.d9(b))if(a instanceof A.P){s=A.dG(a)
if(s!=null)return s}return A.ab(a)},
ab(a){if(a instanceof A.c)return A.bp(a)
if(Array.isArray(a))return A.ce(a)
return A.cL(J.W(a))},
ce(a){var s=a[v.arrayRti],r=t.r
if(s==null)return r
if(s.constructor!==r.constructor)return r
return s},
bp(a){var s=a.$ti
return s!=null?s:A.cL(a)},
cL(a){var s=a.constructor,r=s.$ccache
if(r!=null)return r
return A.fc(a,s)},
fc(a,b){var s=a instanceof A.P?Object.getPrototypeOf(Object.getPrototypeOf(a)).constructor:b,r=A.eK(v.typeUniverse,s.name)
b.$ccache=r
return r},
fR(a){var s,r=v.types,q=r[a]
if(typeof q=="string"){s=A.cb(v.typeUniverse,q,!1)
r[a]=s
return s}return q},
fQ(a){return A.V(A.bp(a))},
fC(a){var s=a instanceof A.P?A.dG(a):null
if(s!=null)return s
if(t.R.b(a))return J.e1(a).a
if(Array.isArray(a))return A.ce(a)
return A.ab(a)},
V(a){var s=a.r
return s==null?a.r=new A.ca(a):s},
G(a){return A.V(A.cb(v.typeUniverse,a,!1))},
fb(a){var s=this
s.b=A.fA(s)
return s.b(a)},
fA(a){var s,r,q,p
if(a===t.K)return A.fl
if(A.Y(a))return A.fp
s=a.w
if(s===6)return A.f9
if(s===1)return A.dz
if(s===7)return A.fg
r=A.fz(a)
if(r!=null)return r
if(s===8){q=a.x
if(a.y.every(A.Y)){a.f="$i"+q
if(q==="j")return A.fj
if(a===t.m)return A.fi
return A.fo}}else if(s===10){p=A.fN(a.x,a.y)
return p==null?A.dz:p}return A.f7},
fz(a){if(a.w===8){if(a===t.S)return A.dx
if(a===t.i||a===t.H)return A.fk
if(a===t.N)return A.fn
if(a===t.y)return A.ch}return null},
fa(a){var s=this,r=A.f6
if(A.Y(s))r=A.eY
else if(s===t.K)r=A.eV
else if(A.ac(s)){r=A.f8
if(s===t.t)r=A.eR
else if(s===t.x)r=A.eX
else if(s===t.u)r=A.eN
else if(s===t.M)r=A.eU
else if(s===t.I)r=A.eP
else if(s===t.G)r=A.eS}else if(s===t.S)r=A.eQ
else if(s===t.N)r=A.eW
else if(s===t.y)r=A.eM
else if(s===t.H)r=A.eT
else if(s===t.i)r=A.eO
else if(s===t.m)r=A.cK
s.a=r
return s.a(a)},
f7(a){var s=this
if(a==null)return A.ac(s)
return A.fW(v.typeUniverse,A.fV(a,s),s)},
f9(a){if(a==null)return!0
return this.x.b(a)},
fo(a){var s,r=this
if(a==null)return A.ac(r)
s=r.f
if(a instanceof A.c)return!!a[s]
return!!J.W(a)[s]},
fj(a){var s,r=this
if(a==null)return A.ac(r)
if(typeof a!="object")return!1
if(Array.isArray(a))return!0
s=r.f
if(a instanceof A.c)return!!a[s]
return!!J.W(a)[s]},
fi(a){var s=this
if(a==null)return!1
if(typeof a=="object"){if(a instanceof A.c)return!!a[s.f]
return!0}if(typeof a=="function")return!0
return!1},
dy(a){if(typeof a=="object"){if(a instanceof A.c)return t.m.b(a)
return!0}if(typeof a=="function")return!0
return!1},
f6(a){var s=this
if(a==null){if(A.ac(s))return a}else if(s.b(a))return a
throw A.u(A.ds(a,s),new Error())},
f8(a){var s=this
if(a==null||s.b(a))return a
throw A.u(A.ds(a,s),new Error())},
ds(a,b){return new A.aG("TypeError: "+A.dd(a,A.y(b,null)))},
dd(a,b){return A.bv(a)+": type '"+A.y(A.fC(a),null)+"' is not a subtype of type '"+b+"'"},
B(a,b){return new A.aG("TypeError: "+A.dd(a,b))},
fg(a){var s=this
return s.x.b(a)||A.cF(v.typeUniverse,s).b(a)},
fl(a){return a!=null},
eV(a){if(a!=null)return a
throw A.u(A.B(a,"Object"),new Error())},
fp(a){return!0},
eY(a){return a},
dz(a){return!1},
ch(a){return!0===a||!1===a},
eM(a){if(!0===a)return!0
if(!1===a)return!1
throw A.u(A.B(a,"bool"),new Error())},
eN(a){if(!0===a)return!0
if(!1===a)return!1
if(a==null)return a
throw A.u(A.B(a,"bool?"),new Error())},
eO(a){if(typeof a=="number")return a
throw A.u(A.B(a,"double"),new Error())},
eP(a){if(typeof a=="number")return a
if(a==null)return a
throw A.u(A.B(a,"double?"),new Error())},
dx(a){return typeof a=="number"&&Math.floor(a)===a},
eQ(a){if(typeof a=="number"&&Math.floor(a)===a)return a
throw A.u(A.B(a,"int"),new Error())},
eR(a){if(typeof a=="number"&&Math.floor(a)===a)return a
if(a==null)return a
throw A.u(A.B(a,"int?"),new Error())},
fk(a){return typeof a=="number"},
eT(a){if(typeof a=="number")return a
throw A.u(A.B(a,"num"),new Error())},
eU(a){if(typeof a=="number")return a
if(a==null)return a
throw A.u(A.B(a,"num?"),new Error())},
fn(a){return typeof a=="string"},
eW(a){if(typeof a=="string")return a
throw A.u(A.B(a,"String"),new Error())},
eX(a){if(typeof a=="string")return a
if(a==null)return a
throw A.u(A.B(a,"String?"),new Error())},
cK(a){if(A.dy(a))return a
throw A.u(A.B(a,"JSObject"),new Error())},
eS(a){if(a==null)return a
if(A.dy(a))return a
throw A.u(A.B(a,"JSObject?"),new Error())},
dB(a,b){var s,r,q
for(s="",r="",q=0;q<a.length;++q,r=", ")s+=r+A.y(a[q],b)
return s},
fu(a,b){var s,r,q,p,o,n,m=a.x,l=a.y
if(""===m)return"("+A.dB(l,b)+")"
s=l.length
r=m.split(",")
q=r.length-s
for(p="(",o="",n=0;n<s;++n,o=", "){p+=o
if(q===0)p+="{"
p+=A.y(l[n],b)
if(q>=0)p+=" "+r[q];++q}return p+"})"},
dt(a3,a4,a5){var s,r,q,p,o,n,m,l,k,j,i,h,g,f,e,d,c,b,a,a0,a1=", ",a2=null
if(a5!=null){s=a5.length
if(a4==null)a4=A.a8([],t.s)
else a2=a4.length
r=a4.length
for(q=s;q>0;--q)a4.push("T"+(r+q))
for(p=t.X,o="<",n="",q=0;q<s;++q,n=a1){m=a4.length
l=m-1-q
if(!(l>=0))return A.E(a4,l)
o=o+n+a4[l]
k=a5[q]
j=k.w
if(!(j===2||j===3||j===4||j===5||k===p))o+=" extends "+A.y(k,a4)}o+=">"}else o=""
p=a3.x
i=a3.y
h=i.a
g=h.length
f=i.b
e=f.length
d=i.c
c=d.length
b=A.y(p,a4)
for(a="",a0="",q=0;q<g;++q,a0=a1)a+=a0+A.y(h[q],a4)
if(e>0){a+=a0+"["
for(a0="",q=0;q<e;++q,a0=a1)a+=a0+A.y(f[q],a4)
a+="]"}if(c>0){a+=a0+"{"
for(a0="",q=0;q<c;q+=3,a0=a1){a+=a0
if(d[q+1])a+="required "
a+=A.y(d[q+2],a4)+" "+d[q]}a+="}"}if(a2!=null){a4.toString
a4.length=a2}return o+"("+a+") => "+b},
y(a,b){var s,r,q,p,o,n,m,l=a.w
if(l===5)return"erased"
if(l===2)return"dynamic"
if(l===3)return"void"
if(l===1)return"Never"
if(l===4)return"any"
if(l===6){s=a.x
r=A.y(s,b)
q=s.w
return(q===11||q===12?"("+r+")":r)+"?"}if(l===7)return"FutureOr<"+A.y(a.x,b)+">"
if(l===8){p=A.fF(a.x)
o=a.y
return o.length>0?p+("<"+A.dB(o,b)+">"):p}if(l===10)return A.fu(a,b)
if(l===11)return A.dt(a,b,null)
if(l===12)return A.dt(a.x,b,a.y)
if(l===13){n=a.x
m=b.length
n=m-1-n
if(!(n>=0&&n<m))return A.E(b,n)
return b[n]}return"?"},
fF(a){var s=A.dM(a)
if(s!=null)return s
return"minified:"+a},
eL(a,b){var s=a.tR[b]
while(typeof s=="string")s=a.tR[s]
return s},
eK(a,b){var s,r,q,p,o,n=a.eT,m=n[b]
if(m==null)return A.cb(a,b,!1)
else if(typeof m=="number"){s=m
r=A.aJ(a,5,"#")
q=A.cd(s)
for(p=0;p<s;++p)q[p]=r
o=A.aI(a,b,q)
n[b]=o
return o}else return m},
eI(a,b){return A.dp(a.tR,b)},
eH(a,b){return A.dp(a.eT,b)},
cb(a,b,c){var s,r=a.eC,q=r.get(b)
if(q!=null)return q
s=A.dn(a,null,b,!1)
r.set(b,s)
return s},
cc(a,b,c){var s,r,q=b.z
if(q==null)q=b.z=new Map()
s=q.get(c)
if(s!=null)return s
r=A.dn(a,b,c,!0)
q.set(c,r)
return r},
eJ(a,b,c){var s,r,q,p=b.Q
if(p==null)p=b.Q=new Map()
s=c.as
r=p.get(s)
if(r!=null)return r
q=A.cI(a,b,c.w===9?c.y:[c])
p.set(s,q)
return q},
dn(a,b,c,d){return A.ez(A.et(a,b,c,d))},
N(a,b){b.a=A.fa
b.b=A.fb
return b},
aJ(a,b,c){var s,r,q=a.eC.get(c)
if(q!=null)return q
s=new A.D(null,null)
s.w=b
s.as=c
r=A.N(a,s)
a.eC.set(c,r)
return r},
dl(a,b,c){var s,r=b.as+"?",q=a.eC.get(r)
if(q!=null)return q
s=A.eF(a,b,r,c)
a.eC.set(r,s)
return s},
eF(a,b,c,d){var s,r,q
if(d){s=b.w
r=!0
if(!A.Y(b))if(!(b===t.P||b===t.T))if(s!==6)r=s===7&&A.ac(b.x)
if(r)return b
else if(s===1)return t.P}q=new A.D(null,null)
q.w=6
q.x=b
q.as=c
return A.N(a,q)},
dk(a,b,c){var s,r=b.as+"/",q=a.eC.get(r)
if(q!=null)return q
s=A.eD(a,b,r,c)
a.eC.set(r,s)
return s},
eD(a,b,c,d){var s,r
if(d){s=b.w
if(A.Y(b)||b===t.K)return b
else if(s===1)return A.aI(a,"a_",[b])
else if(b===t.P||b===t.T)return t.a}r=new A.D(null,null)
r.w=7
r.x=b
r.as=c
return A.N(a,r)},
eG(a,b){var s,r,q=""+b+"^",p=a.eC.get(q)
if(p!=null)return p
s=new A.D(null,null)
s.w=13
s.x=b
s.as=q
r=A.N(a,s)
a.eC.set(q,r)
return r},
aH(a){var s,r,q,p=a.length
for(s="",r="",q=0;q<p;++q,r=",")s+=r+a[q].as
return s},
eC(a){var s,r,q,p,o,n=a.length
for(s="",r="",q=0;q<n;q+=3,r=","){p=a[q]
o=a[q+1]?"!":":"
s+=r+p+o+a[q+2].as}return s},
aI(a,b,c){var s,r,q,p=b
if(c.length>0)p+="<"+A.aH(c)+">"
s=a.eC.get(p)
if(s!=null)return s
r=new A.D(null,null)
r.w=8
r.x=b
r.y=c
if(c.length>0)r.c=c[0]
r.as=p
q=A.N(a,r)
a.eC.set(p,q)
return q},
cI(a,b,c){var s,r,q,p,o,n
if(b.w===9){s=b.x
r=b.y.concat(c)}else{r=c
s=b}q=s.as+(";<"+A.aH(r)+">")
p=a.eC.get(q)
if(p!=null)return p
o=new A.D(null,null)
o.w=9
o.x=s
o.y=r
o.as=q
n=A.N(a,o)
a.eC.set(q,n)
return n},
dm(a,b,c){var s,r,q="+"+(b+"("+A.aH(c)+")"),p=a.eC.get(q)
if(p!=null)return p
s=new A.D(null,null)
s.w=10
s.x=b
s.y=c
s.as=q
r=A.N(a,s)
a.eC.set(q,r)
return r},
dj(a,b,c){var s,r,q,p,o,n=b.as,m=c.a,l=m.length,k=c.b,j=k.length,i=c.c,h=i.length,g="("+A.aH(m)
if(j>0){s=l>0?",":""
g+=s+"["+A.aH(k)+"]"}if(h>0){s=l>0?",":""
g+=s+"{"+A.eC(i)+"}"}r=n+(g+")")
q=a.eC.get(r)
if(q!=null)return q
p=new A.D(null,null)
p.w=11
p.x=b
p.y=c
p.as=r
o=A.N(a,p)
a.eC.set(r,o)
return o},
cJ(a,b,c,d){var s,r=b.as+("<"+A.aH(c)+">"),q=a.eC.get(r)
if(q!=null)return q
s=A.eE(a,b,c,r,d)
a.eC.set(r,s)
return s},
eE(a,b,c,d,e){var s,r,q,p,o,n,m,l
if(e){s=c.length
r=A.cd(s)
for(q=0,p=0;p<s;++p){o=c[p]
if(o.w===1){r[p]=o;++q}}if(q>0){n=A.U(a,b,r,0)
m=A.a9(a,c,r,0)
return A.cJ(a,n,m,c!==m)}}l=new A.D(null,null)
l.w=12
l.x=b
l.y=c
l.as=d
return A.N(a,l)},
et(a,b,c,d){return{u:a,e:b,r:c,s:[],p:0,n:d}},
ez(a){var s,r,q,p,o,n,m,l=a.r,k=a.s
for(s=l.length,r=0;r<s;){q=l.charCodeAt(r)
if(q>=48&&q<=57)r=A.ev(r+1,q,l,k)
else if((((q|32)>>>0)-97&65535)<26||q===95||q===36||q===124)r=A.dh(a,r,l,k,!1)
else if(q===46)r=A.dh(a,r,l,k,!0)
else{++r
switch(q){case 44:break
case 58:k.push(!1)
break
case 33:k.push(!0)
break
case 59:k.push(A.T(a.u,a.e,k.pop()))
break
case 94:k.push(A.eG(a.u,k.pop()))
break
case 35:k.push(A.aJ(a.u,5,"#"))
break
case 64:k.push(A.aJ(a.u,2,"@"))
break
case 126:k.push(A.aJ(a.u,3,"~"))
break
case 60:k.push(a.p)
a.p=k.length
break
case 62:A.ex(a,k)
break
case 38:A.ew(a,k)
break
case 63:p=a.u
k.push(A.dl(p,A.T(p,a.e,k.pop()),a.n))
break
case 47:p=a.u
k.push(A.dk(p,A.T(p,a.e,k.pop()),a.n))
break
case 40:k.push(-3)
k.push(a.p)
a.p=k.length
break
case 41:A.eu(a,k)
break
case 91:k.push(a.p)
a.p=k.length
break
case 93:o=k.splice(a.p)
A.di(a.u,a.e,o)
a.p=k.pop()
k.push(o)
k.push(-1)
break
case 123:k.push(a.p)
a.p=k.length
break
case 125:o=k.splice(a.p)
A.eA(a.u,a.e,o)
a.p=k.pop()
k.push(o)
k.push(-2)
break
case 43:n=l.indexOf("(",r)
k.push(l.substring(r,n))
k.push(-4)
k.push(a.p)
a.p=k.length
r=n+1
break
default:throw"Bad character "+q}}}m=k.pop()
return A.T(a.u,a.e,m)},
ev(a,b,c,d){var s,r,q=b-48
for(s=c.length;a<s;++a){r=c.charCodeAt(a)
if(!(r>=48&&r<=57))break
q=q*10+(r-48)}d.push(q)
return a},
dh(a,b,c,d,e){var s,r,q,p,o,n,m=b+1
for(s=c.length;m<s;++m){r=c.charCodeAt(m)
if(r===46){if(e)break
e=!0}else{if(!((((r|32)>>>0)-97&65535)<26||r===95||r===36||r===124))q=r>=48&&r<=57
else q=!0
if(!q)break}}p=c.substring(b,m)
if(e){s=a.u
o=a.e
if(o.w===9)o=o.x
n=A.eL(s,o.x)[p]
if(n==null)A.cy('No "'+p+'" in "'+A.el(o)+'"')
d.push(A.cc(s,o,n))}else d.push(p)
return m},
ex(a,b){var s,r=a.u,q=A.dg(a,b),p=b.pop()
if(typeof p=="string")b.push(A.aI(r,p,q))
else{s=A.T(r,a.e,p)
switch(s.w){case 11:b.push(A.cJ(r,s,q,a.n))
break
default:b.push(A.cI(r,s,q))
break}}},
eu(a,b){var s,r,q,p=a.u,o=b.pop(),n=null,m=null
if(typeof o=="number")switch(o){case-1:n=b.pop()
break
case-2:m=b.pop()
break
default:b.push(o)
break}else b.push(o)
s=A.dg(a,b)
o=b.pop()
switch(o){case-3:o=b.pop()
if(n==null)n=p.sEA
if(m==null)m=p.sEA
r=A.T(p,a.e,o)
q=new A.bl()
q.a=s
q.b=n
q.c=m
b.push(A.dj(p,r,q))
return
case-4:b.push(A.dm(p,b.pop(),s))
return
default:throw A.h(A.aR("Unexpected state under `()`: "+A.l(o)))}},
ew(a,b){var s=b.pop()
if(0===s){b.push(A.aJ(a.u,1,"0&"))
return}if(1===s){b.push(A.aJ(a.u,4,"1&"))
return}throw A.h(A.aR("Unexpected extended operation "+A.l(s)))},
dg(a,b){var s=b.splice(a.p)
A.di(a.u,a.e,s)
a.p=b.pop()
return s},
T(a,b,c){if(typeof c=="string")return A.aI(a,c,a.sEA)
else if(typeof c=="number"){b.toString
return A.ey(a,b,c)}else return c},
di(a,b,c){var s,r=c.length
for(s=0;s<r;++s)c[s]=A.T(a,b,c[s])},
eA(a,b,c){var s,r=c.length
for(s=2;s<r;s+=3)c[s]=A.T(a,b,c[s])},
ey(a,b,c){var s,r,q=b.w
if(q===9){if(c===0)return b.x
s=b.y
r=s.length
if(c<=r)return s[c-1]
c-=r
b=b.x
q=b.w}else if(c===0)return b
if(q!==8)throw A.h(A.aR("Indexed base must be an interface type"))
s=b.y
if(c<=s.length)return s[c-1]
throw A.h(A.aR("Bad index "+c+" for "+b.h(0)))},
fW(a,b,c){var s,r=b.d
if(r==null)r=b.d=new Map()
s=r.get(c)
if(s==null){s=A.r(a,b,null,c,null)
r.set(c,s)}return s},
r(a,b,c,d,e){var s,r,q,p,o,n,m,l,k,j,i
if(b===d)return!0
if(A.Y(d))return!0
s=b.w
if(s===4)return!0
if(A.Y(b))return!1
if(b.w===1)return!0
r=s===13
if(r)if(A.r(a,c[b.x],c,d,e))return!0
q=d.w
p=t.P
if(b===p||b===t.T){if(q===7)return A.r(a,b,c,d.x,e)
return d===p||d===t.T||q===6}if(d===t.K){if(s===7)return A.r(a,b.x,c,d,e)
return s!==6}if(s===7){if(!A.r(a,b.x,c,d,e))return!1
return A.r(a,A.cF(a,b),c,d,e)}if(s===6)return A.r(a,p,c,d,e)&&A.r(a,b.x,c,d,e)
if(q===7){if(A.r(a,b,c,d.x,e))return!0
return A.r(a,b,c,A.cF(a,d),e)}if(q===6)return A.r(a,b,c,p,e)||A.r(a,b,c,d.x,e)
if(r)return!1
p=s!==11
if((!p||s===12)&&d===t.Z)return!0
o=s===10
if(o&&d===t.L)return!0
if(q===12){if(b===t.g)return!0
if(s!==12)return!1
n=b.y
m=d.y
l=n.length
if(l!==m.length)return!1
c=c==null?n:n.concat(c)
e=e==null?m:m.concat(e)
for(k=0;k<l;++k){j=n[k]
i=m[k]
if(!A.r(a,j,c,i,e)||!A.r(a,i,e,j,c))return!1}return A.dw(a,b.x,c,d.x,e)}if(q===11){if(b===t.g)return!0
if(p)return!1
return A.dw(a,b,c,d,e)}if(s===8){if(q!==8)return!1
return A.fh(a,b,c,d,e)}if(o&&q===10)return A.fm(a,b,c,d,e)
return!1},
dw(a3,a4,a5,a6,a7){var s,r,q,p,o,n,m,l,k,j,i,h,g,f,e,d,c,b,a,a0,a1,a2
if(!A.r(a3,a4.x,a5,a6.x,a7))return!1
s=a4.y
r=a6.y
q=s.a
p=r.a
o=q.length
n=p.length
if(o>n)return!1
m=n-o
l=s.b
k=r.b
j=l.length
i=k.length
if(o+j<n+i)return!1
for(h=0;h<o;++h){g=q[h]
if(!A.r(a3,p[h],a7,g,a5))return!1}for(h=0;h<m;++h){g=l[h]
if(!A.r(a3,p[o+h],a7,g,a5))return!1}for(h=0;h<i;++h){g=l[m+h]
if(!A.r(a3,k[h],a7,g,a5))return!1}f=s.c
e=r.c
d=f.length
c=e.length
for(b=0,a=0;a<c;a+=3){a0=e[a]
for(;;){if(b>=d)return!1
a1=f[b]
b+=3
if(a0<a1)return!1
a2=f[b-2]
if(a1<a0){if(a2)return!1
continue}g=e[a+1]
if(a2&&!g)return!1
g=f[b-1]
if(!A.r(a3,e[a+2],a7,g,a5))return!1
break}}while(b<d){if(f[b+1])return!1
b+=3}return!0},
fh(a,b,c,d,e){var s,r,q,p,o,n=b.x,m=d.x
while(n!==m){s=a.tR[n]
if(s==null)return!1
if(typeof s=="string"){n=s
continue}r=s[m]
if(r==null)return!1
q=r.length
p=q>0?new Array(q):v.typeUniverse.sEA
for(o=0;o<q;++o)p[o]=A.cc(a,b,r[o])
return A.dq(a,p,null,c,d.y,e)}return A.dq(a,b.y,null,c,d.y,e)},
dq(a,b,c,d,e,f){var s,r=b.length
for(s=0;s<r;++s)if(!A.r(a,b[s],d,e[s],f))return!1
return!0},
fm(a,b,c,d,e){var s,r=b.y,q=d.y,p=r.length
if(p!==q.length)return!1
if(b.x!==d.x)return!1
for(s=0;s<p;++s)if(!A.r(a,r[s],c,q[s],e))return!1
return!0},
ac(a){var s=a.w,r=!0
if(!(a===t.P||a===t.T))if(!A.Y(a))if(s!==6)r=s===7&&A.ac(a.x)
return r},
Y(a){var s=a.w
return s===2||s===3||s===4||s===5||a===t.X},
dp(a,b){var s,r,q=Object.keys(b),p=q.length
for(s=0;s<p;++s){r=q[s]
a[r]=b[r]}},
cd(a){return a>0?new Array(a):v.typeUniverse.sEA},
D:function D(a,b){var _=this
_.a=a
_.b=b
_.r=_.f=_.d=_.c=null
_.w=0
_.as=_.Q=_.z=_.y=_.x=null},
bl:function bl(){this.c=this.b=this.a=null},
ca:function ca(a){this.a=a},
bk:function bk(){},
aG:function aG(a){this.a=a},
eo(){var s,r,q
if(self.scheduleImmediate!=null)return A.fI()
if(self.MutationObserver!=null&&self.document!=null){s={}
r=self.document.createElement("div")
q=self.document.createElement("span")
s.a=null
new self.MutationObserver(A.aM(new A.bU(s),1)).observe(r,{childList:true})
return new A.bT(s,r,q)}else if(self.setImmediate!=null)return A.fJ()
return A.fK()},
ep(a){self.scheduleImmediate(A.aM(new A.bV(a),0))},
eq(a){self.setImmediate(A.aM(new A.bW(a),0))},
er(a){A.eB(0,a)},
eB(a,b){var s=new A.c8()
s.ad(a,b)
return s},
fs(a){return new A.bh(new A.q($.p,a.i("q<0>")),a.i("bh<0>"))},
f0(a,b){a.$2(0,null)
b.b=!0
return b.a},
dr(a,b){A.f1(a,b)},
f_(a,b){b.G(a)},
eZ(a,b){b.U(A.ad(a),A.X(a))},
f1(a,b){var s,r,q=new A.cf(b),p=new A.cg(b)
if(a instanceof A.q)a.a9(q,p,t.z)
else{s=t.z
if(a instanceof A.q)a.X(q,p,s)
else{r=new A.q($.p,t.c)
r.a=8
r.c=a
r.a9(q,p,s)}}},
fH(a){var s=function(b,c){return function(d,e){while(true){try{b(d,e)
break}catch(q){e=q
d=c}}}}(a,1),r=$.p
return r.a6(r,new A.cl(s))},
bs(a){var s
if(t.C.b(a)){s=a.gB()
if(s!=null)return s}return B.b},
fd(a,b){var s=$.p
if(s===B.a)return null
s.aj(s,a,b)
return null},
fe(a,b){if($.p!==B.a)A.fd(a,b)
if(b==null)if(t.C.b(a)){b=a.gB()
if(b==null){A.d8(a,B.b)
b=B.b}}else b=B.b
else if(t.C.b(a))A.d8(a,b)
return new A.C(a,b)},
cH(a,b,c){var s,r,q,p,o={},n=o.a=a
while(s=n.a,(s&4)!==0){n=n.c
o.a=n}if(n===b){s=A.em()
b.L(new A.C(new A.H(!0,n,null,"Cannot complete a future with itself"),s))
return}r=b.a&1
s=n.a=s|r
if((s&24)===0){q=b.c
b.a=b.a&1|4
b.c=n
n.a5(q)
return}if(!c)if(b.c==null)n=(s&16)===0||r!==0
else n=!1
else n=!0
if(n){q=b.E()
b.C(o.a)
A.a6(b,q)
return}b.a^=2
p=b.b
p.v(p,new A.c0(o,b))},
a6(a,b){var s,r,q,p,o,n,m,l,k,j,i,h={},g=h.a=a
for(;;){s={}
r=g.a
q=(r&16)===0
p=!q
if(b==null){if(p&&(r&1)===0){r=g.c
g=g.b
g.a4(g,r.a,r.b)}return}s.a=b
o=b.a
for(g=b;o!=null;g=o,o=n){g.a=null
A.a6(h.a,g)
s.a=o
n=o.a}m=h.a.c
s.b=p
s.c=m
if(q){r=g.c
r=(r&1)!==0||(r&15)===8}else r=!0
if(r){l=g.b.b
k=$.p
if(k!==l)$.p=l
else k=null
g=g.c
if((g&15)===8)new A.c4(s,h,p).$0()
else if(q){if((g&1)!==0)new A.c3(s,m).$0()}else if((g&2)!==0)new A.c2(h,s).$0()
if(k!=null)$.p=k
g=s.c
if(g instanceof A.q){r=s.a.$ti
r=r.i("a_<2>").b(g)||!r.y[1].b(g)}else r=!1
if(r){j=s.a.b
if((g.a&24)!==0){i=j.c
j.c=null
b=j.F(i)
j.a=g.a&30|j.a&1
j.c=g.c
h.a=g
continue}else A.cH(g,j,!0)
return}}j=s.a.b
i=j.c
j.c=null
b=j.F(i)
g=s.b
r=s.c
if(!g){j.a=8
j.c=r}else{j.a=j.a&1|16
j.c=r}h.a=j
g=j}},
fv(a,b){if(t.Q.b(a))return b.a6(b,a)
if(t.v.b(a))return b.a7(b,a)
throw A.h(A.cZ(a,"onError",u.c))},
ft(){var s,r
for(s=$.a7;s!=null;s=$.a7){$.aL=null
r=s.b
$.a7=r
if(r==null)$.aK=null
s.a.$0()}},
fB(){$.cM=!0
try{A.ft()}finally{$.aL=null
$.cM=!1
if($.a7!=null)$.cW().$1(A.dE())}},
dC(a){var s=new A.bi(a),r=$.aK
if(r==null){$.a7=$.aK=s
if(!$.cM)$.cW().$1(A.dE())}else $.aK=r.b=s},
fy(a){var s,r,q,p=$.a7
if(p==null){A.dC(a)
$.aL=$.aK
return}s=new A.bi(a)
r=$.aL
if(r==null){s.b=p
$.a7=$.aL=s}else{q=r.b
s.b=q
$.aL=r.b=s
if(q==null)$.aK=s}},
hd(a){A.cN(a,"stream",t.K)
return new A.bn()},
fw(a,b){A.fy(new A.ck(a,b))},
fx(a,b){if(B.a!==a)b=a.aA(b,t.n)
A.dC(b)},
bU:function bU(a){this.a=a},
bT:function bT(a,b,c){this.a=a
this.b=b
this.c=c},
bV:function bV(a){this.a=a},
bW:function bW(a){this.a=a},
c8:function c8(){},
c9:function c9(a,b){this.a=a
this.b=b},
bh:function bh(a,b){this.a=a
this.b=!1
this.$ti=b},
cf:function cf(a){this.a=a},
cg:function cg(a){this.a=a},
cl:function cl(a){this.a=a},
C:function C(a,b){this.a=a
this.b=b},
bj:function bj(){},
S:function S(a,b){this.a=a
this.$ti=b},
a5:function a5(a,b,c,d,e){var _=this
_.a=null
_.b=a
_.c=b
_.d=c
_.e=d
_.$ti=e},
q:function q(a,b){var _=this
_.a=0
_.b=a
_.c=null
_.$ti=b},
bY:function bY(a,b){this.a=a
this.b=b},
c1:function c1(a,b){this.a=a
this.b=b},
c0:function c0(a,b){this.a=a
this.b=b},
c_:function c_(a,b){this.a=a
this.b=b},
bZ:function bZ(a,b){this.a=a
this.b=b},
c4:function c4(a,b,c){this.a=a
this.b=b
this.c=c},
c5:function c5(a,b){this.a=a
this.b=b},
c6:function c6(a){this.a=a},
c3:function c3(a,b){this.a=a
this.b=b},
c2:function c2(a,b){this.a=a
this.b=b},
bi:function bi(a){this.a=a
this.b=null},
bn:function bn(){},
bR:function bR(){},
bS:function bS(a,b,c){this.a=a
this.b=b
this.c=c},
ck:function ck(a,b){this.a=a
this.b=b},
de(a,b){var s=a[b]
return s===a?null:s},
df(a,b,c){if(c==null)a[b]=a
else a[b]=c},
es(){var s=Object.create(null)
A.df(s,"<non-identifier-key>",s)
delete s["<non-identifier-key>"]
return s},
ef(a,b,c){return A.fP(a,new A.al(b.i("@<0>").t(c).i("al<1,2>")))},
d6(a){var s,r
if(A.cT(a))return"{...}"
s=new A.be("")
try{r={}
$.z.push(a)
s.a+="{"
r.a=!0
a.V(0,new A.bG(r,s))
s.a+="}"}finally{if(0>=$.z.length)return A.E($.z,-1)
$.z.pop()}r=s.a
return r.charCodeAt(0)==0?r:r},
ay:function ay(){},
aA:function aA(a){var _=this
_.a=0
_.e=_.d=_.c=_.b=null
_.$ti=a},
az:function az(a,b){this.a=a
this.$ti=b},
bm:function bm(a,b,c){var _=this
_.a=a
_.b=b
_.c=0
_.d=null
_.$ti=c},
k:function k(){},
Q:function Q(){},
bG:function bG(a,b){this.a=a
this.b=b},
ea(a,b){a=A.u(a,new Error())
a.stack=b.h(0)
throw a},
eg(a,b,c){var s,r
if(a>4294967295)A.cy(A.ek(a,0,4294967295,"length",null))
s=A.a8(new Array(a),c.i("v<0>"))
s.$flags=1
r=s
return r},
da(a,b,c){var s=J.cY(b)
if(!s.l())return a
if(c.length===0){do a+=A.l(s.gm())
while(s.l())}else{a+=A.l(s.gm())
while(s.l())a=a+c+A.l(s.gm())}return a},
em(){return A.X(new Error())},
bv(a){if(typeof a=="number"||A.ch(a)||a==null)return J.aN(a)
if(typeof a=="string")return JSON.stringify(a)
return A.ej(a)},
eb(a,b){A.cN(a,"error",t.K)
A.cN(b,"stackTrace",t.l)
A.ea(a,b)},
aR(a){return new A.aQ(a)},
aO(a,b){return new A.H(!1,null,b,a)},
cZ(a,b,c){return new A.H(!0,a,b,c)},
ek(a,b,c,d,e){return new A.as(b,c,!0,a,d,"Invalid value")},
ed(a,b,c,d){return new A.aT(b,!0,a,d,"Index out of range")},
en(a){return new A.ax(a)},
dc(a){return new A.bf(a)},
cG(a){return new A.av(a)},
Z(a){return new A.aS(a)},
d4(a){return new A.bX(a)},
ee(a,b,c){var s,r
if(A.cT(a)){if(b==="("&&c===")")return"(...)"
return b+"..."+c}s=A.a8([],t.s)
$.z.push(a)
try{A.fq(a,s)}finally{if(0>=$.z.length)return A.E($.z,-1)
$.z.pop()}r=A.da(b,s,", ")+c
return r.charCodeAt(0)==0?r:r},
d5(a,b,c){var s,r
if(A.cT(a))return b+"..."+c
s=new A.be(b)
$.z.push(a)
try{r=s
r.a=A.da(r.a,a,", ")}finally{if(0>=$.z.length)return A.E($.z,-1)
$.z.pop()}s.a+=c
r=s.a
return r.charCodeAt(0)==0?r:r},
fq(a,b){var s,r,q,p,o,n,m,l=a.gp(a),k=0,j=0
for(;;){if(!(k<80||j<3))break
if(!l.l())return
s=A.l(l.gm())
b.push(s)
k+=s.length+2;++j}if(!l.l()){if(j<=5)return
if(0>=b.length)return A.E(b,-1)
r=b.pop()
if(0>=b.length)return A.E(b,-1)
q=b.pop()}else{p=l.gm();++j
if(!l.l()){if(j<=4){b.push(A.l(p))
return}r=A.l(p)
if(0>=b.length)return A.E(b,-1)
q=b.pop()
k+=r.length+2}else{o=l.gm();++j
for(;l.l();p=o,o=n){n=l.gm();++j
if(j>100){for(;;){if(!(k>75&&j>3))break
if(0>=b.length)return A.E(b,-1)
k-=b.pop().length+2;--j}b.push("...")
return}}q=A.l(p)
r=A.l(o)
k+=r.length+q.length+4}}if(j>b.length+2){k+=5
m="..."}else m=null
for(;;){if(!(k>80&&b.length>3))break
if(0>=b.length)return A.E(b,-1)
k-=b.pop().length+2
if(m==null){k+=5
m="..."}}if(m!=null)b.push(m)
b.push(q)
b.push(r)},
cv(a){A.h0(a)},
n:function n(){},
aQ:function aQ(a){this.a=a},
J:function J(){},
H:function H(a,b,c,d){var _=this
_.a=a
_.b=b
_.c=c
_.d=d},
as:function as(a,b,c,d,e,f){var _=this
_.e=a
_.f=b
_.a=c
_.b=d
_.c=e
_.d=f},
aT:function aT(a,b,c,d,e){var _=this
_.f=a
_.a=b
_.b=c
_.c=d
_.d=e},
ax:function ax(a){this.a=a},
bf:function bf(a){this.a=a},
av:function av(a){this.a=a},
aS:function aS(a){this.a=a},
au:function au(){},
bX:function bX(a){this.a=a},
b:function b(){},
t:function t(){},
c:function c(){},
bo:function bo(){},
be:function be(a){this.a=a},
f4(a,b){var s,r,q
if(t.b.b(a))return a
s=t.g.a(v.G.Error)
r=A.l(a)
r=A.fL(s,["Wrapped Dart error thrown from converted Future. See 'error'and 'stack' properties.\n"+r])
if(t.e.b(a))A.cy("Attempting to box non-Dart object.")
q={}
q[$.dZ()]=a
r.error=q
r.stack=b.h(0)
return r},
ec(a){return new v.G.Promise(A.dv(new A.bA(a)))},
bH:function bH(a){this.a=a},
bA:function bA(a){this.a=a},
by:function by(a){this.a=a},
bz:function bz(a){this.a=a},
du(a){var s
if(typeof a=="function")throw A.h(A.aO("Attempting to rewrap a JS function.",null))
s=function(b,c){return function(d){return b(c,d,arguments.length)}}(A.f2,a)
s[$.cz()]=a
return s},
dv(a){var s
if(typeof a=="function")throw A.h(A.aO("Attempting to rewrap a JS function.",null))
s=function(b,c){return function(d,e){return b(c,d,e,arguments.length)}}(A.f3,a)
s[$.cz()]=a
return s},
f2(a,b,c){if(c>=1)return a.$1(b)
return a.$0()},
f3(a,b,c,d){if(d>=2)return a.$2(b,c)
if(d===1)return a.$1(b)
return a.$0()},
dA(a){return a==null||A.ch(a)||typeof a=="number"||typeof a=="string"||t.U.b(a)||t.F.b(a)||t.f.b(a)||t.O.b(a)||t.E.b(a)||t.k.b(a)||t.w.b(a)||t.B.b(a)||t.q.b(a)||t.J.b(a)||t.Y.b(a)},
fX(a){if(A.dA(a))return a
return new A.ct(new A.aA(t.A)).$1(a)},
fL(a,b){var s,r
if(b==null)return new a()
if(b instanceof Array)switch(b.length){case 0:return new a()
case 1:return new a(b[0])
case 2:return new a(b[0],b[1])
case 3:return new a(b[0],b[1],b[2])
case 4:return new a(b[0],b[1],b[2],b[3])}s=[null]
B.f.aa(s,b)
r=a.bind.apply(a,s)
String(r)
return new r()},
h1(a,b){var s=new A.q($.p,b.i("q<0>")),r=new A.S(s,b.i("S<0>"))
a.then(A.aM(new A.cw(r),1),A.aM(new A.cx(r),1))
return s},
ct:function ct(a){this.a=a},
cw:function cw(a){this.a=a},
cx:function cx(a){this.a=a},
fr(a){var s=new A.q($.p,t.D),r=new A.S(s,t.h),q=v.G,p=q.document.createElement("script")
p.src=a
p.onload=A.du(new A.ci(r))
p.onerror=A.du(new A.cj(r,a))
q.document.head.appendChild(p)
return s},
bq(){var s=0,r=A.fs(t.n),q=1,p=[],o,n,m,l,k,j,i,h,g,f,e,d,c,b,a,a0,a1,a2
var $async$bq=A.fH(function(a3,a4){if(a3===1){p.push(a4)
s=q}for(;;)switch(s){case 0:q=3
d=v.G
o=d.RecorderModule!=null
s=!o?6:8
break
case 6:if(!J.cX(d.self.flutter_recorder_force_single_threaded,!0)){c=d.globalThis.crossOriginIsolated
b=(c==null?!1:c)&&d.globalThis.SharedArrayBuffer!=null}else b=!1
n=b
m=n?"mt":"st"
d.self.flutter_recorder_build=m
d.self.flutter_recorder_has_asyncify=n
l="flutter_recorder: loading "+A.l(m)+" WASM build (crossOriginIsolated: "+A.l(d.globalThis.crossOriginIsolated)+")"
A.cv(l)
d.console.log(l)
s=9
return A.dr(A.fr("assets/packages/flutter_recorder/web//libflutter_recorder_plugin"+(n?"_mt":"")+".js"),$async$bq)
case 9:if(d.RecorderModule==null){d=A.cG("RecorderModule not found after loading the glue.")
throw A.h(d)}s=7
break
case 8:d.self.flutter_recorder_build="manual"
A.cv(u.n)
d.console.log(u.n)
case 7:c=t.X
a=A.fX(A.ef(["locateFile",A.dv(new A.cr())],t.N,c))
a.toString
k=A.cK(a)
j=d.RecorderModule(k)
s=10
return A.dr(A.h1(j,c),$async$bq)
case 10:i=a4
if(i==null){d=A.d4("Module initialization failed: Module is null")
throw A.h(d)}h=A.cK(i)
if(o){c=d.self
a0=d.Object.getOwnPropertyDescriptor(h,"Asyncify")
c.flutter_recorder_has_asyncify=(a0==null?null:a0.value)!=null}d.self.RecorderModule=h
A.cv(u.o)
d.console.log(u.o)
q=1
s=5
break
case 3:q=2
a2=p.pop()
g=A.ad(a2)
f=A.X(a2)
e="flutter_recorder: Failed to initialize RecorderModule: "+A.l(g)+"\n"+A.l(f)
A.cv(e)
d=v.G.console
d.error(e)
throw a2
s=5
break
case 2:s=1
break
case 5:return A.f_(null,r)
case 1:return A.eZ(p.at(-1),r)}})
return A.f0($async$bq,r)},
fZ(){v.G.self.flutter_recorder_ready=A.ec(A.bq())},
ci:function ci(a){this.a=a},
cj:function cj(a,b){this.a=a
this.b=b},
cr:function cr(){},
dM(a){return v.mangledGlobalNames[a]},
h0(a){if(typeof dartPrint=="function"){dartPrint(a)
return}if(typeof console=="object"&&typeof console.log!="undefined"){console.log(a)
return}if(typeof print=="function"){print(a)
return}throw"Unable to print message: "+String(a)},
h4(a){throw A.u(new A.aZ("Field '"+a+"' has been assigned during initialization."),new Error())}},B={}
var w=[A,J,B]
var $={}
A.cD.prototype={}
J.e.prototype={
A(a,b){return a===b},
gn(a){return A.bb(a)},
h(a){return"Instance of '"+A.bc(a)+"'"},
gk(a){return A.V(A.cL(this))}}
J.aV.prototype={
h(a){return String(a)},
gn(a){return a?519018:218159},
gk(a){return A.V(t.y)},
$if:1}
J.aj.prototype={
A(a,b){return null==b},
h(a){return"null"},
gn(a){return 0},
$if:1}
J.o.prototype={$im:1}
J.L.prototype={
gn(a){return 0},
h(a){return String(a)}}
J.ba.prototype={}
J.aw.prototype={}
J.A.prototype={
h(a){var s=a[$.dO()]
if(s==null)s=a[$.cz()]
if(s==null)return this.ac(a)
return"JavaScript function for "+J.aN(s)}}
J.a0.prototype={
gn(a){return 0},
h(a){return String(a)}}
J.a1.prototype={
gn(a){return 0},
h(a){return String(a)}}
J.v.prototype={
aa(a,b){var s
a.$flags&1&&A.h5(a,"addAll",2)
if(Array.isArray(b)){this.af(a,b)
return}for(s=J.cY(b);s.l();)a.push(s.gm())},
af(a,b){var s,r=b.length
if(r===0)return
if(a===b)throw A.h(A.Z(a))
for(s=0;s<r;++s)a.push(b[s])},
J(a,b,c){return new A.I(a,b,A.ce(a).i("@<1>").t(c).i("I<1,2>"))},
H(a,b){if(!(b<a.length))return A.E(a,b)
return a[b]},
h(a){return A.d5(a,"[","]")},
gp(a){return new J.aP(a,a.length,A.ce(a).i("aP<1>"))},
gn(a){return A.bb(a)},
gj(a){return a.length},
$id:1,
$ib:1,
$ij:1}
J.aU.prototype={
aH(a){var s,r,q
if(!Array.isArray(a))return null
s=a.$flags|0
if((s&4)!==0)r="const, "
else if((s&2)!==0)r="unmodifiable, "
else r=(s&1)!==0?"fixed, ":""
q="Instance of '"+A.bc(a)+"'"
if(r==="")return q
return q+" ("+r+"length: "+a.length+")"}}
J.bE.prototype={}
J.aP.prototype={
gm(){var s=this.d
return s==null?this.$ti.c.a(s):s},
l(){var s,r=this,q=r.a,p=q.length
if(r.b!==p)throw A.h(A.h3(q))
s=r.c
if(s>=p){r.d=null
return!1}r.d=q[s]
r.c=s+1
return!0}}
J.aX.prototype={
h(a){if(a===0&&1/a<0)return"-0.0"
else return""+a},
gn(a){var s,r,q,p,o=a|0
if(a===o)return o&536870911
s=Math.abs(a)
r=Math.log(s)/0.6931471805599453|0
q=Math.pow(2,r)
p=s<1?s/q:q/s
return((p*9007199254740992|0)+(p*3542243181176521|0))*599197+r*1259&536870911},
az(a,b){var s
if(a>0)s=this.aw(a,b)
else{s=b>31?31:b
s=a>>s>>>0}return s},
aw(a,b){return b>31?0:a>>>b},
gk(a){return A.V(t.H)},
$ii:1}
J.ai.prototype={
gk(a){return A.V(t.S)},
$if:1,
$ia:1}
J.aW.prototype={
gk(a){return A.V(t.i)},
$if:1}
J.ak.prototype={
h(a){return a},
gn(a){var s,r,q
for(s=a.length,r=0,q=0;q<s;++q){r=r+a.charCodeAt(q)&536870911
r=r+((r&524287)<<10)&536870911
r^=r>>6}r=r+((r&67108863)<<3)&536870911
r^=r>>11
return r+((r&16383)<<15)&536870911},
gk(a){return A.V(t.N)},
gj(a){return a.length},
$if:1,
$iw:1}
A.aZ.prototype={
h(a){return"LateInitializationError: "+this.a}}
A.d.prototype={}
A.M.prototype={
gp(a){return new A.a2(this,this.gj(0),this.$ti.i("a2<M.E>"))},
J(a,b,c){return new A.I(this,b,this.$ti.i("@<M.E>").t(c).i("I<1,2>"))}}
A.a2.prototype={
gm(){var s=this.d
return s==null?this.$ti.c.a(s):s},
l(){var s,r=this,q=r.a,p=J.dH(q),o=p.gj(q)
if(r.b!==o)throw A.h(A.Z(q))
s=r.c
if(s>=o){r.d=null
return!1}r.d=p.H(q,s);++r.c
return!0}}
A.R.prototype={
gp(a){var s=this.a
return new A.b0(s.gp(s),this.b,A.bp(this).i("b0<1,2>"))},
gj(a){var s=this.a
return s.gj(s)}}
A.af.prototype={$id:1}
A.b0.prototype={
l(){var s=this,r=s.b
if(r.l()){s.a=s.c.$1(r.gm())
return!0}s.a=null
return!1},
gm(){var s=this.a
return s==null?this.$ti.y[1].a(s):s}}
A.I.prototype={
gj(a){return J.cA(this.a)},
H(a,b){return this.b.$1(J.e0(this.a,b))}}
A.ah.prototype={}
A.at.prototype={}
A.bL.prototype={
q(a){var s,r,q=this,p=new RegExp(q.a).exec(a)
if(p==null)return null
s=Object.create(null)
r=q.b
if(r!==-1)s.arguments=p[r+1]
r=q.c
if(r!==-1)s.argumentsExpr=p[r+1]
r=q.d
if(r!==-1)s.expr=p[r+1]
r=q.e
if(r!==-1)s.method=p[r+1]
r=q.f
if(r!==-1)s.receiver=p[r+1]
return s}}
A.ar.prototype={
h(a){return"Null check operator used on a null value"}}
A.aY.prototype={
h(a){var s,r=this,q="NoSuchMethodError: method not found: '",p=r.b
if(p==null)return"NoSuchMethodError: "+r.a
s=r.c
if(s==null)return q+p+"' ("+r.a+")"
return q+p+"' on '"+s+"' ("+r.a+")"}}
A.bg.prototype={
h(a){var s=this.a
return s.length===0?"Error":"Error: "+s}}
A.bI.prototype={
h(a){return"Throw of null ('"+(this.a===null?"null":"undefined")+"' from JavaScript)"}}
A.ag.prototype={}
A.aF.prototype={
h(a){var s,r=this.b
if(r!=null)return r
r=this.a
s=r!==null&&typeof r==="object"?r.stack:null
return this.b=s==null?"":s},
$iF:1}
A.P.prototype={
h(a){var s=this.constructor,r=s==null?null:s.name
return"Closure '"+A.dN(r==null?"unknown":r)+"'"},
gaI(){return this},
$C:"$1",
$R:1,
$D:null}
A.bt.prototype={$C:"$0",$R:0}
A.bu.prototype={$C:"$2",$R:2}
A.bK.prototype={}
A.bJ.prototype={
h(a){var s=this.$static_name
if(s==null)return"Closure of unknown static method"
return"Closure '"+A.dN(s)+"'"}}
A.ae.prototype={
A(a,b){if(b==null)return!1
if(this===b)return!0
if(!(b instanceof A.ae))return!1
return this.$_target===b.$_target&&this.a===b.a},
gn(a){return(A.cV(this.a)^A.bb(this.$_target))>>>0},
h(a){return"Closure '"+this.$_name+"' of "+("Instance of '"+A.bc(this.a)+"'")}}
A.bd.prototype={
h(a){return"RuntimeError: "+this.a}}
A.al.prototype={
gj(a){return this.a},
gI(){return new A.am(this,this.$ti.i("am<1>"))},
u(a,b){var s,r,q,p,o=null
if(typeof b=="string"){s=this.b
if(s==null)return o
r=s[b]
q=r==null?o:r.b
return q}else if(typeof b=="number"&&(b&0x3fffffff)===b){p=this.c
if(p==null)return o
r=p[b]
q=r==null?o:r.b
return q}else return this.aF(b)},
aF(a){var s,r,q=this.d
if(q==null)return null
s=this.ae(q,a)
r=this.ab(s,a)
if(r<0)return null
return s[r].b},
V(a,b){var s=this,r=s.e,q=s.r
while(r!=null){b.$2(r.a,r.b)
if(q!==s.r)throw A.h(A.Z(s))
r=r.c}},
D(a,b){var s=this,r=new A.bF(a,b)
if(s.e==null)s.e=s.f=r
else s.f=s.f.c=r;++s.a
s.r=s.r+1&1073741823
return r},
ae(a,b){return a[J.br(b)&1073741823]},
ab(a,b){var s,r
if(a==null)return-1
s=a.length
for(r=0;r<s;++r)if(J.cX(a[r].a,b))return r
return-1},
h(a){return A.d6(this)}}
A.bF.prototype={}
A.am.prototype={
gj(a){return this.a.a},
gp(a){var s=this.a
return new A.b_(s,s.r,s.e)}}
A.b_.prototype={
gm(){return this.d},
l(){var s,r=this,q=r.a
if(r.b!==q.r)throw A.h(A.Z(q))
s=r.c
if(s==null){r.d=null
return!1}else{r.d=s.a
r.c=s.c
return!0}}}
A.co.prototype={
$1(a){return this.a(a)},
$S:5}
A.cp.prototype={
$2(a,b){return this.a(a,b)},
$S:6}
A.cq.prototype={
$1(a){return this.a(a)},
$S:7}
A.a3.prototype={
gk(a){return B.t},
$if:1,
$icB:1}
A.ap.prototype={}
A.b1.prototype={
gk(a){return B.u},
$if:1,
$icC:1}
A.a4.prototype={
gj(a){return a.length},
$ix:1}
A.an.prototype={$id:1,$ib:1,$ij:1}
A.ao.prototype={$id:1,$ib:1,$ij:1}
A.b2.prototype={
gk(a){return B.v},
$if:1,
$ibw:1}
A.b3.prototype={
gk(a){return B.w},
$if:1,
$ibx:1}
A.b4.prototype={
gk(a){return B.x},
$if:1,
$ibB:1}
A.b5.prototype={
gk(a){return B.y},
$if:1,
$ibC:1}
A.b6.prototype={
gk(a){return B.z},
$if:1,
$ibD:1}
A.b7.prototype={
gk(a){return B.A},
$if:1,
$ibN:1}
A.b8.prototype={
gk(a){return B.B},
$if:1,
$ibO:1}
A.aq.prototype={
gk(a){return B.C},
gj(a){return a.length},
$if:1,
$ibP:1}
A.b9.prototype={
gk(a){return B.D},
gj(a){return a.length},
$if:1,
$ibQ:1}
A.aB.prototype={}
A.aC.prototype={}
A.aD.prototype={}
A.aE.prototype={}
A.D.prototype={
i(a){return A.cc(v.typeUniverse,this,a)},
t(a){return A.eJ(v.typeUniverse,this,a)}}
A.bl.prototype={}
A.ca.prototype={
h(a){return A.y(this.a,null)}}
A.bk.prototype={
h(a){return this.a}}
A.aG.prototype={$iJ:1}
A.bU.prototype={
$1(a){var s=this.a,r=s.a
s.a=null
r.$0()},
$S:3}
A.bT.prototype={
$1(a){var s,r
this.a.a=a
s=this.b
r=this.c
s.firstChild?s.removeChild(r):s.appendChild(r)},
$S:8}
A.bV.prototype={
$0(){this.a.$0()},
$S:4}
A.bW.prototype={
$0(){this.a.$0()},
$S:4}
A.c8.prototype={
ad(a,b){if(self.setTimeout!=null)self.setTimeout(A.aM(new A.c9(this,b),0),a)
else throw A.h(A.en("`setTimeout()` not found."))}}
A.c9.prototype={
$0(){this.b.$0()},
$S:0}
A.bh.prototype={
G(a){var s,r=this
if(a==null)a=r.$ti.c.a(a)
if(!r.b)r.a.a_(a)
else{s=r.a
if(r.$ti.i("a_<1>").b(a))s.a0(a)
else s.a1(a)}},
U(a,b){var s
if(b==null)b=A.bs(a)
s=this.a
if(this.b)s.M(new A.C(a,b))
else s.L(new A.C(a,b))}}
A.cf.prototype={
$1(a){return this.a.$2(0,a)},
$S:1}
A.cg.prototype={
$2(a,b){this.a.$2(1,new A.ag(a,b))},
$S:9}
A.cl.prototype={
$2(a,b){this.a(a,b)},
$S:10}
A.C.prototype={
h(a){return A.l(this.a)},
$in:1,
gB(){return this.b}}
A.bj.prototype={
U(a,b){var s=this.a
if((s.a&30)!==0)throw A.h(A.cG("Future already completed"))
s.L(A.fe(a,b))},
T(a){return this.U(a,null)}}
A.S.prototype={
G(a){var s=this.a
if((s.a&30)!==0)throw A.h(A.cG("Future already completed"))
s.a_(a)},
aB(){return this.G(null)}}
A.a5.prototype={
aG(a){var s
if((this.c&15)!==6)return!0
s=this.b.b
return s.S(s,this.d,a.a)},
aE(a){var s,r=this.e,q=null,p=a.a,o=this.b.b
if(t.Q.b(r))q=o.aq(o,r,p,a.b)
else q=o.S(o,r,p)
try{p=q
return p}catch(s){if(t._.b(A.ad(s))){if((this.c&1)!==0)throw A.h(A.aO("The error handler of Future.then must return a value of the returned future's type","onError"))
throw A.h(A.aO("The error handler of Future.catchError must return a value of the future's type","onError"))}else throw s}}}
A.q.prototype={
X(a,b,c){var s,r,q=$.p
if(q===B.a){if(b!=null&&!t.Q.b(b)&&!t.v.b(b))throw A.h(A.cZ(b,"onError",u.c))}else{a=q.a7(q,a)
if(b!=null)b=A.fv(b,q)}s=new A.q(q,c.i("q<0>"))
r=b==null?1:3
this.K(new A.a5(s,r,a,b,this.$ti.i("@<1>").t(c).i("a5<1,2>")))
return s},
a9(a,b,c){var s=new A.q($.p,c.i("q<0>"))
this.K(new A.a5(s,19,a,b,this.$ti.i("@<1>").t(c).i("a5<1,2>")))
return s},
av(a){this.a=this.a&1|16
this.c=a},
C(a){this.a=a.a&30|this.a&1
this.c=a.c},
K(a){var s=this,r=s.a
if(r<=3){a.a=s.c
s.c=a}else{if((r&4)!==0){r=s.c
if((r.a&24)===0){r.K(a)
return}s.C(r)}r=s.b
r.v(r,new A.bY(s,a))}},
a5(a){var s,r,q,p,o,n=this,m={}
m.a=a
if(a==null)return
s=n.a
if(s<=3){r=n.c
n.c=a
if(r!=null){q=a.a
for(p=a;q!=null;p=q,q=o)o=q.a
p.a=r}}else{if((s&4)!==0){s=n.c
if((s.a&24)===0){s.a5(a)
return}n.C(s)}m.a=n.F(a)
s=n.b
s.v(s,new A.c1(m,n))}},
E(){var s=this.c
this.c=null
return this.F(s)},
F(a){var s,r,q
for(s=a,r=null;s!=null;r=s,s=q){q=s.a
s.a=r}return r},
a1(a){var s=this,r=s.E()
s.a=8
s.c=a
A.a6(s,r)},
ah(a){var s=this.E()
this.C(a)
A.a6(this,s)},
M(a){var s=this.E()
this.av(a)
A.a6(this,s)},
a_(a){if(this.$ti.i("a_<1>").b(a)){this.a0(a)
return}this.ag(a)},
ag(a){var s
this.a^=2
s=this.b
s.v(s,new A.c_(this,a))},
a0(a){A.cH(a,this,!1)
return},
L(a){var s
this.a^=2
s=this.b
s.v(s,new A.bZ(this,a))},
$ia_:1}
A.bY.prototype={
$0(){A.a6(this.a,this.b)},
$S:0}
A.c1.prototype={
$0(){A.a6(this.b,this.a.a)},
$S:0}
A.c0.prototype={
$0(){A.cH(this.a.a,this.b,!0)},
$S:0}
A.c_.prototype={
$0(){this.a.a1(this.b)},
$S:0}
A.bZ.prototype={
$0(){this.a.M(this.b)},
$S:0}
A.c4.prototype={
$0(){var s,r,q,p,o,n,m,l,k=this,j=null
try{q=k.a.a
p=q.b.b
j=p.a8(p,q.d)}catch(o){s=A.ad(o)
r=A.X(o)
if(k.c&&k.b.a.c.a===s){q=k.a
q.c=k.b.a.c}else{q=s
p=r
if(p==null)p=A.bs(q)
n=k.a
n.c=new A.C(q,p)
q=n}q.b=!0
return}if(j instanceof A.q&&(j.a&24)!==0){if((j.a&16)!==0){q=k.a
q.c=j.c
q.b=!0}return}if(j instanceof A.q){m=k.b.a
l=new A.q(m.b,m.$ti)
j.X(new A.c5(l,m),new A.c6(l),t.n)
q=k.a
q.c=l
q.b=!1}},
$S:0}
A.c5.prototype={
$1(a){this.a.ah(this.b)},
$S:3}
A.c6.prototype={
$2(a,b){this.a.M(new A.C(a,b))},
$S:11}
A.c3.prototype={
$0(){var s,r,q,p,o,n
try{q=this.a
p=q.a
o=p.b.b
q.c=o.S(o,p.d,this.b)}catch(n){s=A.ad(n)
r=A.X(n)
q=s
p=r
if(p==null)p=A.bs(q)
o=this.a
o.c=new A.C(q,p)
o.b=!0}},
$S:0}
A.c2.prototype={
$0(){var s,r,q,p,o,n,m,l=this
try{s=l.a.a.c
p=l.b
if(p.a.aG(s)&&p.a.e!=null){p.c=p.a.aE(s)
p.b=!1}}catch(o){r=A.ad(o)
q=A.X(o)
p=l.a.a.c
if(p.a===r){n=l.b
n.c=p
p=n}else{p=r
n=q
if(n==null)n=A.bs(p)
m=l.b
m.c=new A.C(p,n)
p=m}p.b=!0}},
$S:0}
A.bi.prototype={}
A.bn.prototype={}
A.bR.prototype={
aA(a,b){return new A.bS(this,this.an(this,a),b)},
a4(a,b,c){var s,r,q,p,o,n,m,l=null
if(l==null){A.fw(b,c)
return}s=l.gY()
r=s.gaJ()
q=$.p
try{$.p=r
l.aD(s,s.gR(),a,b,c)
$.p=q}catch(n){p=A.ad(n)
o=A.X(n)
$.p=q
m=b===p?c:o
r.a4(s,p,m)}},
au(a,b){var s,r,q=$.p
if(q===a)return b.$0()
s=q
$.p=a
try{q=b.$0()
return q}finally{$.p=s}r=null.gY()
return null.aK(r,r.gR(),a,b)},
a8(a,b){return this.au(a,b,t.z)},
ar(a,b,c){var s,r,q=$.p
if(q===a)return b.$1(c)
s=q
$.p=a
try{q=b.$1(c)
return q}finally{$.p=s}r=null.gY()
return null.aD(r,r.gR(),a,b,c)},
S(a,b,c){var s=t.z
return this.ar(a,b,c,s,s)},
ap(a,b,c,d){var s,r,q=$.p
if(q===a)return b.$2(c,d)
s=q
$.p=a
try{q=b.$2(c,d)
return q}finally{$.p=s}r=null.gY()
return null.aL(r,r.gR(),a,b,c,d)},
aq(a,b,c,d){var s=t.z
return this.ap(a,b,c,d,s,s,s)},
am(a,b){return b},
an(a,b){return this.am(a,b,t.z)},
ao(a,b){return b},
a7(a,b){var s=t.z
return this.ao(a,b,s,s)},
al(a,b){return b},
a6(a,b){var s=t.z
return this.al(a,b,s,s,s)},
aj(a,b,c){return null},
v(a,b){A.fx(a,b)
return}}
A.bS.prototype={
$0(){var s=this.a
return s.a8(s,this.b)},
$S(){return this.c.i("0()")}}
A.ck.prototype={
$0(){A.eb(this.a,this.b)},
$S:0}
A.ay.prototype={
gj(a){return this.a},
gI(){return new A.az(this,this.$ti.i("az<1>"))},
aC(a){var s,r
if(typeof a=="string"&&a!=="__proto__"){s=this.b
return s==null?!1:s[a]!=null}else if(typeof a=="number"&&(a&1073741823)===a){r=this.c
return r==null?!1:r[a]!=null}else return this.ai(a)},
ai(a){var s=this.d
if(s==null)return!1
return this.P(this.a3(s,a),a)>=0},
u(a,b){var s,r,q
if(typeof b=="string"&&b!=="__proto__"){s=this.b
r=s==null?null:A.de(s,b)
return r}else if(typeof b=="number"&&(b&1073741823)===b){q=this.c
r=q==null?null:A.de(q,b)
return r}else return this.ak(b)},
ak(a){var s,r,q=this.d
if(q==null)return null
s=this.a3(q,a)
r=this.P(s,a)
return r<0?null:s[r+1]},
Z(a,b,c){var s,r,q,p=this,o=p.d
if(o==null)o=p.d=A.es()
s=A.cV(b)&1073741823
r=o[s]
if(r==null){A.df(o,s,[b,c]);++p.a
p.e=null}else{q=p.P(r,b)
if(q>=0)r[q+1]=c
else{r.push(b,c);++p.a
p.e=null}}},
V(a,b){var s,r,q,p,o,n=this,m=n.a2()
for(s=m.length,r=n.$ti.y[1],q=0;q<s;++q){p=m[q]
o=n.u(0,p)
b.$2(p,o==null?r.a(o):o)
if(m!==n.e)throw A.h(A.Z(n))}},
a2(){var s,r,q,p,o,n,m,l,k,j,i=this,h=i.e
if(h!=null)return h
h=A.eg(i.a,null,t.z)
s=i.b
r=0
if(s!=null){q=Object.getOwnPropertyNames(s)
p=q.length
for(o=0;o<p;++o){h[r]=q[o];++r}}n=i.c
if(n!=null){q=Object.getOwnPropertyNames(n)
p=q.length
for(o=0;o<p;++o){h[r]=+q[o];++r}}m=i.d
if(m!=null){q=Object.getOwnPropertyNames(m)
p=q.length
for(o=0;o<p;++o){l=m[q[o]]
k=l.length
for(j=0;j<k;j+=2){h[r]=l[j];++r}}}return i.e=h},
a3(a,b){return a[A.cV(b)&1073741823]}}
A.aA.prototype={
P(a,b){var s,r,q
if(a==null)return-1
s=a.length
for(r=0;r<s;r+=2){q=a[r]
if(q==null?b==null:q===b)return r}return-1}}
A.az.prototype={
gj(a){return this.a.a},
gp(a){var s=this.a
return new A.bm(s,s.a2(),this.$ti.i("bm<1>"))}}
A.bm.prototype={
gm(){var s=this.d
return s==null?this.$ti.c.a(s):s},
l(){var s=this,r=s.b,q=s.c,p=s.a
if(r!==p.e)throw A.h(A.Z(p))
else if(q>=r.length){s.d=null
return!1}else{s.d=r[q]
s.c=q+1
return!0}}}
A.k.prototype={
gp(a){return new A.a2(a,a.length,A.ab(a).i("a2<k.E>"))},
H(a,b){if(!(b<a.length))return A.E(a,b)
return a[b]},
J(a,b,c){return new A.I(a,b,A.ab(a).i("@<k.E>").t(c).i("I<1,2>"))},
h(a){return A.d5(a,"[","]")}}
A.Q.prototype={
V(a,b){var s,r,q,p
for(s=this.gI(),s=s.gp(s),r=A.bp(this).y[1];s.l();){q=s.gm()
p=this.u(0,q)
b.$2(q,p==null?r.a(p):p)}},
gj(a){var s=this.gI()
return s.gj(s)},
h(a){return A.d6(this)}}
A.bG.prototype={
$2(a,b){var s,r=this.a
if(!r.a)this.b.a+=", "
r.a=!1
r=this.b
s=A.l(a)
r.a=(r.a+=s)+": "
s=A.l(b)
r.a+=s},
$S:12}
A.n.prototype={
gB(){return A.ei(this)}}
A.aQ.prototype={
h(a){var s=this.a
if(s!=null)return"Assertion failed: "+A.bv(s)
return"Assertion failed"}}
A.J.prototype={}
A.H.prototype={
gO(){return"Invalid argument"+(!this.a?"(s)":"")},
gN(){return""},
h(a){var s=this,r=s.c,q=r==null?"":" ("+r+")",p=s.d,o=p==null?"":": "+p,n=s.gO()+q+o
if(!s.a)return n
return n+s.gN()+": "+A.bv(s.gW())},
gW(){return this.b}}
A.as.prototype={
gW(){return this.b},
gO(){return"RangeError"},
gN(){var s,r=this.e,q=this.f
if(r==null)s=q!=null?": Not less than or equal to "+A.l(q):""
else if(q==null)s=": Not greater than or equal to "+A.l(r)
else if(q>r)s=": Not in inclusive range "+A.l(r)+".."+A.l(q)
else s=q<r?": Valid value range is empty":": Only valid value is "+A.l(r)
return s}}
A.aT.prototype={
gW(){return this.b},
gO(){return"RangeError"},
gN(){if(this.b<0)return": index must not be negative"
var s=this.f
if(s===0)return": no indices are valid"
return": index should be less than "+s},
gj(a){return this.f}}
A.ax.prototype={
h(a){return"Unsupported operation: "+this.a}}
A.bf.prototype={
h(a){return"UnimplementedError: "+this.a}}
A.av.prototype={
h(a){return"Bad state: "+this.a}}
A.aS.prototype={
h(a){var s=this.a
if(s==null)return"Concurrent modification during iteration."
return"Concurrent modification during iteration: "+A.bv(s)+"."}}
A.au.prototype={
h(a){return"Stack Overflow"},
gB(){return null},
$in:1}
A.bX.prototype={
h(a){return"Exception: "+this.a}}
A.b.prototype={
J(a,b,c){return A.eh(this,b,A.bp(this).i("b.E"),c)},
gj(a){var s,r=this.gp(this)
for(s=0;r.l();)++s
return s},
h(a){return A.ee(this,"(",")")}}
A.t.prototype={
gn(a){return A.c.prototype.gn.call(this,0)},
h(a){return"null"}}
A.c.prototype={$ic:1,
A(a,b){return this===b},
gn(a){return A.bb(this)},
h(a){return"Instance of '"+A.bc(this)+"'"},
gk(a){return A.fQ(this)},
toString(){return this.h(this)}}
A.bo.prototype={
h(a){return""},
$iF:1}
A.be.prototype={
gj(a){return this.a.length},
h(a){var s=this.a
return s.charCodeAt(0)==0?s:s}}
A.bH.prototype={
h(a){return"Promise was rejected with a value of `"+(this.a?"undefined":"null")+"`."}}
A.bA.prototype={
$2(a,b){this.a.X(new A.by(a),new A.bz(b),t.X)},
$S:13}
A.by.prototype={
$1(a){var s=this.a
return s.call(s)},
$S:14}
A.bz.prototype={
$2(a,b){var s=A.f4(a,b),r=this.a
r.call(r,s)
return s},
$S:15}
A.ct.prototype={
$1(a){var s,r,q,p
if(A.dA(a))return a
s=this.a
if(s.aC(a))return s.u(0,a)
if(a instanceof A.Q){r={}
s.Z(0,a,r)
for(s=a.gI(),s=s.gp(s);s.l();){q=s.gm()
r[q]=this.$1(a.u(0,q))}return r}else if(t.W.b(a)){p=[]
s.Z(0,a,p)
B.f.aa(p,J.e2(a,this,t.z))
return p}else return a},
$S:16}
A.cw.prototype={
$1(a){return this.a.G(a)},
$S:1}
A.cx.prototype={
$1(a){if(a==null)return this.a.T(new A.bH(a===undefined))
return this.a.T(a)},
$S:1}
A.ci.prototype={
$1(a){return this.a.aB()},
$S:17}
A.cj.prototype={
$1(a){this.a.T(new A.av("Failed to load script: "+this.b))},
$S:18}
A.cr.prototype={
$2(a,b){var s=a
return"assets/packages/flutter_recorder/web/"+A.l(s)},
$S:19};(function aliases(){var s=J.L.prototype
s.ac=s.h})();(function installTearOffs(){var s=hunkHelpers._static_1,r=hunkHelpers._static_0
s(A,"fI","ep",2)
s(A,"fJ","eq",2)
s(A,"fK","er",2)
r(A,"dE","fB",0)})();(function inheritance(){var s=hunkHelpers.mixin,r=hunkHelpers.inherit,q=hunkHelpers.inheritMany
r(A.c,null)
q(A.c,[A.cD,J.e,A.at,J.aP,A.n,A.b,A.a2,A.b0,A.ah,A.bL,A.bI,A.ag,A.aF,A.P,A.Q,A.bF,A.b_,A.D,A.bl,A.ca,A.c8,A.bh,A.C,A.bj,A.a5,A.q,A.bi,A.bn,A.bR,A.bm,A.k,A.au,A.bX,A.t,A.bo,A.be,A.bH])
q(J.e,[J.aV,J.aj,J.o,J.a0,J.a1,J.aX,J.ak])
q(J.o,[J.L,J.v,A.a3,A.ap])
q(J.L,[J.ba,J.aw,J.A])
r(J.aU,A.at)
r(J.bE,J.v)
q(J.aX,[J.ai,J.aW])
q(A.n,[A.aZ,A.J,A.aY,A.bg,A.bd,A.bk,A.aQ,A.H,A.ax,A.bf,A.av,A.aS])
q(A.b,[A.d,A.R])
q(A.d,[A.M,A.am,A.az])
r(A.af,A.R)
r(A.I,A.M)
r(A.ar,A.J)
q(A.P,[A.bt,A.bu,A.bK,A.co,A.cq,A.bU,A.bT,A.cf,A.c5,A.by,A.ct,A.cw,A.cx,A.ci,A.cj])
q(A.bK,[A.bJ,A.ae])
q(A.Q,[A.al,A.ay])
q(A.bu,[A.cp,A.cg,A.cl,A.c6,A.bG,A.bA,A.bz,A.cr])
q(A.ap,[A.b1,A.a4])
q(A.a4,[A.aB,A.aD])
r(A.aC,A.aB)
r(A.an,A.aC)
r(A.aE,A.aD)
r(A.ao,A.aE)
q(A.an,[A.b2,A.b3])
q(A.ao,[A.b4,A.b5,A.b6,A.b7,A.b8,A.aq,A.b9])
r(A.aG,A.bk)
q(A.bt,[A.bV,A.bW,A.c9,A.bY,A.c1,A.c0,A.c_,A.bZ,A.c4,A.c3,A.c2,A.bS,A.ck])
r(A.S,A.bj)
r(A.aA,A.ay)
q(A.H,[A.as,A.aT])
s(A.aB,A.k)
s(A.aC,A.ah)
s(A.aD,A.k)
s(A.aE,A.ah)})()
var v={G:typeof self!="undefined"?self:globalThis,typeUniverse:{eC:new Map(),tR:{},eT:{},tPV:{},sEA:[]},mangledGlobalNames:{a:"int",i:"double",dJ:"num",w:"String",dF:"bool",t:"Null",j:"List",c:"Object",ha:"Map",m:"JSObject"},mangledNames:{},types:["~()","~(@)","~(~())","t(@)","t()","@(@)","@(@,w)","@(w)","t(~())","t(@,F)","~(a,@)","t(c,F)","~(c?,c?)","t(A,A)","c?(~)","c(c,F)","c?(c?)","~(m)","t(m)","w(w,w?)"],interceptorsByTag:null,leafTags:null,arrayRti:Symbol("$ti")}
A.eI(v.typeUniverse,JSON.parse('{"A":"L","ba":"L","aw":"L","hb":"a3","aV":{"e":[],"f":[]},"aj":{"e":[],"f":[]},"o":{"e":[],"m":[]},"L":{"o":[],"e":[],"m":[]},"a0":{"e":[]},"a1":{"e":[]},"v":{"j":["1"],"o":[],"d":["1"],"e":[],"m":[],"b":["1"]},"aU":{"at":[]},"bE":{"v":["1"],"j":["1"],"o":[],"d":["1"],"e":[],"m":[],"b":["1"]},"aX":{"i":[],"e":[]},"ai":{"i":[],"a":[],"e":[],"f":[]},"aW":{"i":[],"e":[],"f":[]},"ak":{"w":[],"e":[],"f":[]},"aZ":{"n":[]},"d":{"b":["1"]},"M":{"d":["1"],"b":["1"]},"R":{"b":["2"],"b.E":"2"},"af":{"R":["1","2"],"d":["2"],"b":["2"],"b.E":"2"},"I":{"M":["2"],"d":["2"],"b":["2"],"b.E":"2","M.E":"2"},"ar":{"J":[],"n":[]},"aY":{"n":[]},"bg":{"n":[]},"aF":{"F":[]},"bd":{"n":[]},"al":{"Q":["1","2"]},"am":{"d":["1"],"b":["1"],"b.E":"1"},"a3":{"o":[],"e":[],"m":[],"cB":[],"f":[]},"ap":{"o":[],"e":[],"m":[]},"b1":{"o":[],"cC":[],"e":[],"m":[],"f":[]},"a4":{"x":["1"],"o":[],"e":[],"m":[]},"an":{"k":["i"],"j":["i"],"x":["i"],"o":[],"d":["i"],"e":[],"m":[],"b":["i"]},"ao":{"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"]},"b2":{"bw":[],"k":["i"],"j":["i"],"x":["i"],"o":[],"d":["i"],"e":[],"m":[],"b":["i"],"f":[],"k.E":"i"},"b3":{"bx":[],"k":["i"],"j":["i"],"x":["i"],"o":[],"d":["i"],"e":[],"m":[],"b":["i"],"f":[],"k.E":"i"},"b4":{"bB":[],"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"],"f":[],"k.E":"a"},"b5":{"bC":[],"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"],"f":[],"k.E":"a"},"b6":{"bD":[],"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"],"f":[],"k.E":"a"},"b7":{"bN":[],"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"],"f":[],"k.E":"a"},"b8":{"bO":[],"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"],"f":[],"k.E":"a"},"aq":{"bP":[],"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"],"f":[],"k.E":"a"},"b9":{"bQ":[],"k":["a"],"j":["a"],"x":["a"],"o":[],"d":["a"],"e":[],"m":[],"b":["a"],"f":[],"k.E":"a"},"bk":{"n":[]},"aG":{"J":[],"n":[]},"C":{"n":[]},"S":{"bj":["1"]},"q":{"a_":["1"]},"ay":{"Q":["1","2"]},"aA":{"ay":["1","2"],"Q":["1","2"]},"az":{"d":["1"],"b":["1"],"b.E":"1"},"aQ":{"n":[]},"J":{"n":[]},"H":{"n":[]},"as":{"n":[]},"aT":{"n":[]},"ax":{"n":[]},"bf":{"n":[]},"av":{"n":[]},"aS":{"n":[]},"au":{"n":[]},"bo":{"F":[]},"bD":{"j":["a"],"d":["a"],"b":["a"]},"bQ":{"j":["a"],"d":["a"],"b":["a"]},"bP":{"j":["a"],"d":["a"],"b":["a"]},"bB":{"j":["a"],"d":["a"],"b":["a"]},"bN":{"j":["a"],"d":["a"],"b":["a"]},"bC":{"j":["a"],"d":["a"],"b":["a"]},"bO":{"j":["a"],"d":["a"],"b":["a"]},"bw":{"j":["i"],"d":["i"],"b":["i"]},"bx":{"j":["i"],"d":["i"],"b":["i"]}}'))
A.eH(v.typeUniverse,JSON.parse('{"d":1,"ah":1,"b_":1,"a4":1,"bn":1}'))
var u={c:"Error handler must accept one Object or one Object and a StackTrace as arguments, and return a value of the returned future's type",o:"flutter_recorder: RecorderModule initialized and set globally.",n:"flutter_recorder: loading manual WASM build"}
var t=(function rtii(){var s=A.cP
return{J:s("cB"),Y:s("cC"),V:s("d<@>"),C:s("n"),B:s("bw"),q:s("bx"),Z:s("h9"),O:s("bB"),k:s("bC"),U:s("bD"),b:s("e"),W:s("b<@>"),s:s("v<w>"),r:s("v<@>"),T:s("aj"),m:s("m"),g:s("A"),p:s("x<@>"),e:s("o"),j:s("j<@>"),P:s("t"),K:s("c"),L:s("hc"),l:s("F"),N:s("w"),R:s("f"),_:s("J"),E:s("bN"),w:s("bO"),f:s("bP"),F:s("bQ"),o:s("aw"),h:s("S<~>"),c:s("q<@>"),D:s("q<~>"),A:s("aA<c?,c?>"),y:s("dF"),i:s("i"),z:s("@"),v:s("@(c)"),Q:s("@(c,F)"),S:s("a"),a:s("a_<t>?"),G:s("m?"),X:s("c?"),x:s("w?"),u:s("dF?"),I:s("i?"),t:s("a?"),M:s("dJ?"),H:s("dJ"),n:s("~")}})();(function constants(){B.o=J.e.prototype
B.f=J.v.prototype
B.p=J.ai.prototype
B.q=J.A.prototype
B.r=J.o.prototype
B.h=J.ba.prototype
B.c=J.aw.prototype
B.d=function getTagFallback(o) {
  var s = Object.prototype.toString.call(o);
  return s.substring(8, s.length - 1);
}
B.i=function() {
  var toStringFunction = Object.prototype.toString;
  function getTag(o) {
    var s = toStringFunction.call(o);
    return s.substring(8, s.length - 1);
  }
  function getUnknownTag(object, tag) {
    if (/^HTML[A-Z].*Element$/.test(tag)) {
      var name = toStringFunction.call(object);
      if (name == "[object Object]") return null;
      return "HTMLElement";
    }
  }
  function getUnknownTagGenericBrowser(object, tag) {
    if (object instanceof HTMLElement) return "HTMLElement";
    return getUnknownTag(object, tag);
  }
  function prototypeForTag(tag) {
    if (typeof window == "undefined") return null;
    if (typeof window[tag] == "undefined") return null;
    var constructor = window[tag];
    if (typeof constructor != "function") return null;
    return constructor.prototype;
  }
  function discriminator(tag) { return null; }
  var isBrowser = typeof HTMLElement == "function";
  return {
    getTag: getTag,
    getUnknownTag: isBrowser ? getUnknownTagGenericBrowser : getUnknownTag,
    prototypeForTag: prototypeForTag,
    discriminator: discriminator };
}
B.n=function(getTagFallback) {
  return function(hooks) {
    if (typeof navigator != "object") return hooks;
    var userAgent = navigator.userAgent;
    if (typeof userAgent != "string") return hooks;
    if (userAgent.indexOf("DumpRenderTree") >= 0) return hooks;
    if (userAgent.indexOf("Chrome") >= 0) {
      function confirm(p) {
        return typeof window == "object" && window[p] && window[p].name == p;
      }
      if (confirm("Window") && confirm("HTMLElement")) return hooks;
    }
    hooks.getTag = getTagFallback;
  };
}
B.j=function(hooks) {
  if (typeof dartExperimentalFixupGetTag != "function") return hooks;
  hooks.getTag = dartExperimentalFixupGetTag(hooks.getTag);
}
B.m=function(hooks) {
  if (typeof navigator != "object") return hooks;
  var userAgent = navigator.userAgent;
  if (typeof userAgent != "string") return hooks;
  if (userAgent.indexOf("Firefox") == -1) return hooks;
  var getTag = hooks.getTag;
  var quickMap = {
    "BeforeUnloadEvent": "Event",
    "DataTransfer": "Clipboard",
    "GeoGeolocation": "Geolocation",
    "Location": "!Location",
    "WorkerMessageEvent": "MessageEvent",
    "XMLDocument": "!Document"};
  function getTagFirefox(o) {
    var tag = getTag(o);
    return quickMap[tag] || tag;
  }
  hooks.getTag = getTagFirefox;
}
B.l=function(hooks) {
  if (typeof navigator != "object") return hooks;
  var userAgent = navigator.userAgent;
  if (typeof userAgent != "string") return hooks;
  if (userAgent.indexOf("Trident/") == -1) return hooks;
  var getTag = hooks.getTag;
  var quickMap = {
    "BeforeUnloadEvent": "Event",
    "DataTransfer": "Clipboard",
    "HTMLDDElement": "HTMLElement",
    "HTMLDTElement": "HTMLElement",
    "HTMLPhraseElement": "HTMLElement",
    "Position": "Geoposition"
  };
  function getTagIE(o) {
    var tag = getTag(o);
    var newTag = quickMap[tag];
    if (newTag) return newTag;
    if (tag == "Object") {
      if (window.DataView && (o instanceof window.DataView)) return "DataView";
    }
    return tag;
  }
  function prototypeForTagIE(tag) {
    var constructor = window[tag];
    if (constructor == null) return null;
    return constructor.prototype;
  }
  hooks.getTag = getTagIE;
  hooks.prototypeForTag = prototypeForTagIE;
}
B.k=function(hooks) {
  var getTag = hooks.getTag;
  var prototypeForTag = hooks.prototypeForTag;
  function getTagFixed(o) {
    var tag = getTag(o);
    if (tag == "Document") {
      if (!!o.xmlVersion) return "!Document";
      return "!HTMLDocument";
    }
    return tag;
  }
  function prototypeForTagFixed(tag) {
    if (tag == "Document") return null;
    return prototypeForTag(tag);
  }
  hooks.getTag = getTagFixed;
  hooks.prototypeForTag = prototypeForTagFixed;
}
B.e=function(hooks) { return hooks; }

B.a=new A.bR()
B.b=new A.bo()
B.t=A.G("cB")
B.u=A.G("cC")
B.v=A.G("bw")
B.w=A.G("bx")
B.x=A.G("bB")
B.y=A.G("bC")
B.z=A.G("bD")
B.A=A.G("bN")
B.B=A.G("bO")
B.C=A.G("bP")
B.D=A.G("bQ")})();(function staticFields(){$.c7=null
$.z=A.a8([],A.cP("v<c>"))
$.d7=null
$.d1=null
$.d0=null
$.dI=null
$.dD=null
$.dL=null
$.cm=null
$.cs=null
$.cS=null
$.a7=null
$.aK=null
$.aL=null
$.cM=!1
$.p=B.a})();(function lazyInitializers(){var s=hunkHelpers.lazyFinal
s($,"h8","dO",()=>A.cn("_$dart_dartClosure"))
s($,"h7","cz",()=>A.cn("_$dart_dartClosure_dartJSInterop"))
s($,"hq","e_",()=>A.a8([new J.aU()],A.cP("v<at>")))
s($,"he","dP",()=>A.K(A.bM({
toString:function(){return"$receiver$"}})))
s($,"hf","dQ",()=>A.K(A.bM({$method$:null,
toString:function(){return"$receiver$"}})))
s($,"hg","dR",()=>A.K(A.bM(null)))
s($,"hh","dS",()=>A.K(function(){var $argumentsExpr$="$arguments$"
try{null.$method$($argumentsExpr$)}catch(r){return r.message}}()))
s($,"hk","dV",()=>A.K(A.bM(void 0)))
s($,"hl","dW",()=>A.K(function(){var $argumentsExpr$="$arguments$"
try{(void 0).$method$($argumentsExpr$)}catch(r){return r.message}}()))
s($,"hj","dU",()=>A.K(A.db(null)))
s($,"hi","dT",()=>A.K(function(){try{null.$method$}catch(r){return r.message}}()))
s($,"hn","dY",()=>A.K(A.db(void 0)))
s($,"hm","dX",()=>A.K(function(){try{(void 0).$method$}catch(r){return r.message}}()))
s($,"ho","cW",()=>A.eo())
s($,"hp","dZ",()=>Symbol("jsBoxedDartObjectProperty"))})();(function nativeSupport(){!function(){var s=function(a){var m={}
m[a]=1
return Object.keys(hunkHelpers.convertToFastObject(m))[0]}
v.getIsolateTag=function(a){return s("___dart_"+a+v.isolateTag)}
var r="___dart_isolate_tags_"
var q=Object[r]||(Object[r]=Object.create(null))
var p="_ZxYxX"
for(var o=0;;o++){var n=s(p+"_"+o+"_")
if(!(n in q)){q[n]=1
v.isolateTag=n
break}}v.dispatchPropertyName=v.getIsolateTag("dispatch_record")}()
hunkHelpers.setOrUpdateInterceptorsByTag({ArrayBuffer:A.a3,SharedArrayBuffer:A.a3,ArrayBufferView:A.ap,DataView:A.b1,Float32Array:A.b2,Float64Array:A.b3,Int16Array:A.b4,Int32Array:A.b5,Int8Array:A.b6,Uint16Array:A.b7,Uint32Array:A.b8,Uint8ClampedArray:A.aq,CanvasPixelArray:A.aq,Uint8Array:A.b9})
hunkHelpers.setOrUpdateLeafTags({ArrayBuffer:true,SharedArrayBuffer:true,ArrayBufferView:false,DataView:true,Float32Array:true,Float64Array:true,Int16Array:true,Int32Array:true,Int8Array:true,Uint16Array:true,Uint32Array:true,Uint8ClampedArray:true,CanvasPixelArray:true,Uint8Array:false})
A.a4.$nativeSuperclassTag="ArrayBufferView"
A.aB.$nativeSuperclassTag="ArrayBufferView"
A.aC.$nativeSuperclassTag="ArrayBufferView"
A.an.$nativeSuperclassTag="ArrayBufferView"
A.aD.$nativeSuperclassTag="ArrayBufferView"
A.aE.$nativeSuperclassTag="ArrayBufferView"
A.ao.$nativeSuperclassTag="ArrayBufferView"})()
Function.prototype.$0=function(){return this()}
Function.prototype.$1=function(a){return this(a)}
Function.prototype.$2=function(a,b){return this(a,b)}
Function.prototype.$3=function(a,b,c){return this(a,b,c)}
Function.prototype.$4=function(a,b,c,d){return this(a,b,c,d)}
Function.prototype.$5=function(a,b,c,d,e){return this(a,b,c,d,e)}
Function.prototype.$6=function(a,b,c,d,e,f){return this(a,b,c,d,e,f)}
Function.prototype.$1$1=function(a){return this(a)}
convertAllToFastObject(w)
convertToFastObject($);(function(a){if(typeof document==="undefined"){a(null)
return}if(typeof document.currentScript!="undefined"){a(document.currentScript)
return}var s=document.scripts
function onLoad(b){for(var q=0;q<s.length;++q){s[q].removeEventListener("load",onLoad,false)}a(b.target)}for(var r=0;r<s.length;++r){s[r].addEventListener("load",onLoad,false)}})(function(a){v.currentScript=a
var s=A.fZ
if(typeof dartMainRunner==="function"){dartMainRunner(s,[])}else{s([])}})})()
//# sourceMappingURL=init_recorder_module.dart.js.map
