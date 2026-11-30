"use client";

import { useId } from "react";
import {
  formatDateTime,
  telemetryDateTimeOptions,
} from "@/lib/presentation/pet-labels";

function InlineScript({ html }: { html: string }) {
  return (
    <script
      type={typeof window === "undefined" ? "text/javascript" : "text/plain"}
      suppressHydrationWarning
      dangerouslySetInnerHTML={{ __html: html }}
    />
  );
}

/** Formats a timestamp in the browser's zone before paint, without hydration drift. */
export function LocalDateTime({ date }: { date: Date | null }) {
  const id = useId();
  if (!date || Number.isNaN(date.getTime())) return <time>—</time>;

  const iso = date.toISOString();
  const html = `
(function(){
  var node=document.getElementById(${JSON.stringify(id)});
  if(!node) return;
  var value=new Date(${JSON.stringify(iso)});
  if(isNaN(value.getTime())) return;
  var options=${JSON.stringify(telemetryDateTimeOptions)};
  var formatter=function(extra){return new Intl.DateTimeFormat("es-AR",Object.assign({},options,extra))};
  var zone=formatter({timeZoneName:"short"}).formatToParts(value).find(function(part){return part.type==="timeZoneName"});
  var offset=formatter({timeZoneName:"shortOffset"}).formatToParts(value).find(function(part){return part.type==="timeZoneName"});
  node.textContent=formatter({}).format(value)+" "+(zone?zone.value:"")+" ("+(offset?offset.value:"")+")";
})();`;

  return (
    <>
      <time dateTime={iso} suppressHydrationWarning>
        {formatDateTime(date)}
      </time>
      <InlineScript html={html} />
    </>
  );
}
